#include <gametools/building/anchors.hpp>
#include <gametools/building/projection.hpp>
#include <gametools/building/rigid.hpp>
#include <bit>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "rigid_test.cpp:%d\n", line); ++failures; }
    };
    constexpr double h = std::numbers::sqrt2 / 2;
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr FaceAlignment settings{20, 12.5, .001, 1.e-8, 1.e-8};
    constexpr std::array<std::uint8_t, 24> order{
        0,2,5,1,3,4,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23};
    constexpr std::array cube{PoseMember{{}, {10,10,10}}};
    constexpr std::array rod{PoseMember{{}, {10,10,50}}};
    // 端面投影按矩形轮廓算距离，只有上次选中的同一端享有退出余量。
    constexpr SnapWindow window{10,15,200,4};
    const auto aim = [&](double x, bool retained = false) {
        return project_end({x,0,250},{0,0,-1},rod[0].half,1,window,retained);
    };
    const auto center = aim(0), edge = aim(19);
    check(center && center->score == 0 && center->point == LocalPoint{0,0,50}, __LINE__);
    check(edge && edge->depth == 200 && edge->point == LocalPoint{10,0,50} &&
          std::abs(edge->score-.045) < 1.e-9, __LINE__);
    check(aim(20) && !aim(22) && aim(22,true) && !aim(26,true), __LINE__);
    check(window.at_edge(4,10,false) && !window.at_edge(6,10,false) && window.at_edge(6,10,true) &&
          !window.at_edge(10,10,true), __LINE__);
    check(window.radius(500,false) == 25 && window.radius(5000,true) == 60 &&
          project_end({30,0,-550},{0,0,1},rod[0].half,-1,window,false), __LINE__);
    const auto above = project_end({-200,0,56},{1,0,0},rod[0].half,1,window,false);
    check(above && above->point == LocalPoint{10,0,50}, __LINE__);
    check(!project_end({0,0,250},{0,0,1},rod[0].half,1,window,true) &&
          !project_end({0,0,250},{0,0,-1},rod[0].half,0,window,false) &&
          !project_end({0,0,250},{0,0,-1},rod[0].half,1,{15,10,200,4},false) &&
          !project_end({nan,0,250},{0,0,-1},rod[0].half,1,window,false), __LINE__);
    const auto mask = [&](const auto& parts) { return distinct_poses(parts, order, settings.tolerance); };
    check(mask(cube) == 1 && mask(rod) == (1u | 1u<<2 | 1u<<5), __LINE__);
    auto directed = rod;
    directed[0].directed = true;
    check(std::popcount(mask(directed)) == 6, __LINE__);

    // 三根横梁拼成平板，整体平移不增加姿态。单侧换材和有向接口分别打破一组对称。
    std::array plate{rod[0], rod[0], rod[0]};
    for (int i = 0; i < 3; ++i) plate[i].pose = {{50,20.*i,10}, {0,h,0,h}};
    const auto base = ground_grip(plate,{0,0,1},.001,settings.rotation);
    const auto rim = ground_grip(plate,{0,0,1},.001,settings.rotation,LocalPoint{0,1,0});
    check(std::popcount(mask(plate)) == 6 && base && base->member == 1 && base->offset == LocalPoint{}, __LINE__);
    check(rim && base && rim->member == base->member && std::abs(rim->offset[0]) < 1.e-8 &&
          rim->offset[1] == 30 && rim->offset[2] == 0, __LINE__);
    plate[0].kind = 1;
    check(std::popcount(mask(plate)) == 12, __LINE__);
    plate[0].directed = true;
    check(std::popcount(mask(plate)) == 24, __LINE__);
    auto repeated = order;
    repeated.back() = 0;
    check(!distinct_poses(rod,repeated,.001) && !distinct_poses({},order,.001) &&
          !distinct_poses(rod,order,0), __LINE__);

    // 网格原点跟随原料。截短保留原格心，短到没有格心时回到面心。
    check(primary_side({-1,1,0}) == -1 && face_normal(-2) == LocalPoint{0,-1,0} &&
          primary_side({1,nan,0}) == 0 && face_normal(4) == LocalPoint{}, __LINE__);
    const auto row = face_anchors(rod[0].half,0,1,20,1.e-8);
    const auto cut = face_anchors({10,10,40},15,-2,20,1.e-8);
    const auto tiny = face_anchors({10,10,4},15,2,20,1.e-8);
    const auto cap = face_anchors(rod[0].half,0,-3,20,1.e-8);
    check(cut && cut->count == 4 && cut->first == LocalPoint{0,-10,-25} && cut->at(3)[2] == 35, __LINE__);
    check(tiny && tiny->count == 1 && tiny->first == LocalPoint{0,10,0}, __LINE__);
    check(cap && cap->count == 1 && cap->nearest(500) == LocalPoint{0,0,-50}, __LINE__);
    check(!face_anchors(rod[0].half,0,0,20,0) && !face_anchors(rod[0].half,0,1,0,0), __LINE__);
    if (!row || row->count != 5) return 1;
    check(row->nearest(10) == row->at(2) && row->nearest(-100) == row->first, __LINE__);
    check(row->nearest_if(0, [](LocalPoint p){ return p[2] != 0; }) == row->at(1) &&
          !row->nearest_if(0, [](LocalPoint){ return false; }), __LINE__);

    const MountFace face{{}, rod[0].half, 1, {10,0,0}, {10,0,0}};
    const auto slide = [&](double z, std::span<const PoseMember> parts) {
        auto target = face;
        target.hit[2] = z;
        target.seat = row->nearest(z);
        return align_face(parts, target, settings);
    };
    // 居中吸引边界，越界后逐格侧滑，直到两端只搭一格。
    check(slide(12.5,rod) == LocalPoint{20,0,0} && slide(13,rod) == LocalPoint{20,0,20}, __LINE__);
    check(slide(40,rod) == LocalPoint{20,0,60} && slide(50,rod) == LocalPoint{20,0,80} &&
          slide(-50,rod) == LocalPoint{20,0,-80}, __LINE__);
    auto shorter = rod;
    shorter[0].half[2] = 30;
    check(slide(30,shorter) == LocalPoint{20,0,20}, __LINE__);
    // 窄边居中、上移和向下延伸，同一投影覆盖两端。接缝不能把长杆拽向边缘。
    auto narrow = face;
    narrow.half = cube[0].half;
    const auto along = [&](double z) {
        narrow.hit[2] = z;
        return align_face(rod,narrow,settings);
    };
    check(along(-8) == LocalPoint{20,0,-40} && along(-5) == LocalPoint{20,0,-40} &&
          along(4) == LocalPoint{20,0,0} && along(5) == LocalPoint{20,0,40} &&
          along(8) == LocalPoint{20,0,40}, __LINE__);
    auto long_rod = rod;
    long_rod[0].half[2] = 100;
    for (int z : {-9,0,9}) {
        narrow.hit[2] = z;
        check(align_face(long_rod,narrow,settings) == LocalPoint{20,0,z*10.}, __LINE__);
    }
    narrow.joined[2] = true;
    check(along(9) == LocalPoint{20,0,0}, __LINE__);

    // 手调在实际贴合面上连续滑动，反转后仍能抓原稿的同一端。
    auto manual = settings;
    manual.snap_radius = 0;
    manual.grip = LocalPoint{0,0,-1};
    Grip grip{};
    check(align_face(rod,face,manual,nullptr,&grip) == LocalPoint{20,0,50} &&
          grip.point == LocalPoint{-1,0,-1} && grip.half == rod[0].half, __LINE__);
    auto reversed = rod;
    reversed[0].pose.rotation = manual.rotation = {1,0,0,0};
    check(align_face(reversed,face,manual,nullptr,&grip) == LocalPoint{20,0,-50} &&
          grip.point == LocalPoint{-1,0,-1}, __LINE__);
    manual.rotation = settings.rotation;
    manual.grip = slide_grip(grip,{100,0,-11},{1,0,0});
    check(align_face(rod,face,manual) == LocalPoint{20,0,39} &&
          slide_grip(grip,{0,0,500},{1,0,0}) == LocalPoint{-1,0,-1} &&
          slide_grip(grip,{0,0,nan},{1,0,0}) == grip.point, __LINE__);
    auto trimmed = rod;
    trimmed[0].half[2] = 40;
    trimmed[0].start = 15;
    manual.grip = LocalPoint{};
    check(align_face(trimmed,face,manual) == LocalPoint{20,0,0}, __LINE__);

    // 偶数格、截短与钻损件的几何中心可以合法停靠，但不能充当格心。
    // 按原抓点切换手调，最近格心应一致，自动邻位仍各自带回自己的接点。
    narrow.hit[2] = 0;
    const auto centered = [&](const auto& parts, std::optional<LocalPoint> expected) {
        auto mode = settings;
        mode.rotation = parts[0].pose.rotation;
        std::array<FaceMatch,max_face_matches> automatic{};
        const auto count = face_matches(parts,narrow,mode,automatic);
        if (!count || automatic[0].grip.point != LocalPoint{-1,0,0} || automatic[0].anchor != expected) return false;
        for (std::size_t i = 1; i < count; ++i)
            if (automatic[i].anchor != automatic[i].grip.point) return false;
        mode.grip = automatic[0].grip.point;
        mode.snap_radius = 0.;
        std::array<FaceMatch,1> held{};
        return face_matches(parts,narrow,mode,held) == 1 && held[0].anchor == expected &&
               held[0].offset == automatic[0].offset;
    };
    check(centered(long_rod,LocalPoint{-1,0,-.1}), __LINE__);
    check(centered(trimmed,LocalPoint{-1,0,-.125}), __LINE__);
    auto flipped = long_rod;
    flipped[0].pose = {{3,4,5},{1,0,0,0}};
    check(centered(flipped,LocalPoint{-1,0,-.1}), __LINE__);
    const LocalBox remnants[]{{{}, {10,10,5}}, {{0,0,-60}, {10,10,40}}, {{0,0,60}, {10,10,40}}};
    auto drilled = long_rod;
    drilled[0].regions = remnants;
    check(centered(drilled,LocalPoint{-1,0,-.3}), __LINE__);
    drilled[0].regions = std::span(remnants).first(1);
    check(centered(drilled,std::nullopt), __LINE__);

    // 主接点固定，跨越多个拼板接缝时，待放组位移和手动输入保持一致。
    const MountFace top{{},cube[0].half,3,{0,0,10},{0,0,10}};
    for (int i = -60; i <= 60; ++i) {
        manual.grip = LocalPoint{.25,i/60.,0};
        const auto moved = align_face(plate,top,manual);
        check(moved && std::abs((*moved)[0]+62.5) < 1.e-8 &&
              std::abs((*moved)[1]+20.+i*.5) < 1.e-8 && std::abs((*moved)[2]-10.) < 1.e-8, __LINE__);
    }

    // 两根切轴都靠近格心时吸附。超过半径后可连续移动到实体边缘。
    auto magnet = manual;
    magnet.snap_radius = 4;
    magnet.grip = LocalPoint{.34,.6,0};
    std::array<FaceMatch,1> match{};
    check(face_matches(plate,top,magnet,match) == 1 && match[0].anchor &&
          std::abs(match[0].offset[0]+70) < 1.e-8 && std::abs(match[0].offset[1]+40) < 1.e-8 &&
          match[0].grip.point == *match[0].anchor, __LINE__);
    magnet.grip = LocalPoint{0,0,.48};
    check(align_face(rod,face,magnet) == LocalPoint{20,0,-20}, __LINE__);
    magnet.grip = LocalPoint{0,0,.5};
    check(align_face(rod,face,magnet) == LocalPoint{20,0,-25}, __LINE__);
    magnet.grip = LocalPoint{0,0,.88};
    check(align_face(rod,face,magnet) == LocalPoint{20,0,-40}, __LINE__);
    magnet.grip = LocalPoint{0,0,1};
    check(align_face(rod,face,magnet) == LocalPoint{20,0,-50}, __LINE__);
    magnet.grip = LocalPoint{0,0,-.1};
    check(align_face(trimmed,face,magnet) == LocalPoint{20,0,5}, __LINE__);

    // 竖直、倒置、斜向和带空洞的组合逐步上移，跨格时不得反跳。
    // 完整格列的常数候选解与显式枚举全部宿主接点对照。
    const std::array points{row->at(0),row->at(1),row->at(2),row->at(3),row->at(4)};
    const auto sweep = [&](std::span<const PoseMember> parts) {
        auto target = face;
        target.hit[1] = 3;
        target.row = &*row;
        double previous = -1000;
        for (int i = -100; i <= 100; ++i) {
            target.hit[2] = i * .5;
            auto all = target;
            all.row = nullptr;
            all.seats = points;
            const auto move = align_face(parts,target,settings);
            const auto reference = align_face(parts,all,settings);
            if (!move || !reference || (*move)[2] < previous-1.e-8) return false;
            for (int d = 0; d < 3; ++d)
                if (std::abs((*move)[d]-(*reference)[d]) > 1.e-8) return false;
            previous = (*move)[2];
        }
        return true;
    };
    auto turned = rod;
    for (const double angle : {0.,.25,.7,std::numbers::pi/2}) {
        turned[0].pose.rotation = {std::sin(angle),0,0,std::cos(angle)};
        check(sweep(turned), __LINE__);
    }
    std::array fork{cube[0],cube[0]};
    fork[0].pose.center[2] = -50;
    fork[1].pose.center[2] = 50;
    check(sweep(fork), __LINE__);
    auto target = face;
    target.row = &*row;
    target.hit[2] = 12;
    LocalPoint contact{};
    check(align_face(rod,target,settings,&contact,&grip) == LocalPoint{20,0,0} && contact == points[3], __LINE__);
    manual.grip = grip.point;
    check(align_face(rod,target,manual,&contact) == LocalPoint{20,0,0} && contact == points[3], __LINE__);
    manual.grip = slide_grip(grip,{0,0,20},{1,0,0});
    check(align_face(rod,target,manual,&contact) == LocalPoint{20,0,20} && contact == points[3], __LINE__);
    auto seam = target;
    seam.joined[2] = true;
    seam.hit[2] = 49;
    check(align_face(rod,seam,settings) == LocalPoint{20,0,40}, __LINE__);
    seam.host.center[2] = 100;
    seam.hit[2] = -49;
    check(align_face(rod,seam,settings) == LocalPoint{20,0,60}, __LINE__);
    target.seats = std::span(points).first(2);
    check(!align_face(rod,target,settings,&contact) && contact == points[3], __LINE__);
    target.row = nullptr;
    check(align_face(rod,target,settings,&contact) == LocalPoint{20,0,0} && contact == points[1], __LINE__);
    check(align_face(rod,target,manual,&contact) == LocalPoint{20,0,-20} && contact == points[1], __LINE__);
    manual.grip = LocalPoint{0,0,1.01};
    check(!align_face(rod,target,manual,&contact,&grip) && contact == points[1] &&
          grip.point == LocalPoint{-1,0,.4}, __LINE__);

    // 手动翻转后以端面贴合。组合中心为空时，只能选最外层的实体。
    auto horizontal = rod;
    horizontal[0].pose.rotation = {0,h,0,h};
    const auto end = align_face(horizontal,face,settings);
    check(end && std::abs((*end)[0]-60) < 1.e-8 && std::abs((*end)[2]) < 1.e-8, __LINE__);
    std::array gap{cube[0],cube[0],cube[0]};
    gap[0].pose.center[1] = -20;
    gap[1].pose.center[1] = 20;
    gap[2].pose.center[0] = 20;
    const auto fit = align_face(gap,face,settings);
    check(fit && (*fit)[0] == 20 && std::abs((*fit)[1]) == 20, __LINE__);
    manual.grip = LocalPoint{1,1,0};
    check(align_face(gap,face,manual) == LocalPoint{20,-30,0}, __LINE__);
    manual.grip = LocalPoint{0,.1,0};
    check(align_face(gap,face,manual) == LocalPoint{20,-10,0}, __LINE__);
    const auto support = ground_grip(gap,{-1,0,0},0,settings.rotation);
    check(support && support->member == 2 && !ground_grip(gap,{},0,settings.rotation) &&
          !ground_grip(gap,{1,0,0},0,{},manual.grip), __LINE__);

    const RigidPose frame{{10,20,30}, {0,0,h,h}}, member{{2,3,4}, {h,0,0,h}};
    auto rotated_face = face;
    rotated_face.host = frame;
    const auto attached = align_face(rod,rotated_face,settings);
    check(attached && std::abs((*attached)[0]-10) < 1.e-8 && std::abs((*attached)[1]-40) < 1.e-8 &&
          (*attached)[2] == 30, __LINE__);
    const auto moved = transform_pose(member,frame,true);
    check(moved && std::abs(moved->center[0]-13) < 1.e-8 && std::abs(moved->center[1]-22) < 1.e-8 &&
          moved->center[2] == 34 && std::abs(moved->rotation[0]+.5) < 1.e-8, __LINE__);
    auto invalid = frame;
    invalid.rotation = {};
    check(!transform_pose(member,invalid,true) && member.center == LocalPoint{2,3,4} &&
          member.rotation == LocalRotation{h,0,0,h}, __LINE__);
    gap[1].start = nan;
    check(!mask(gap) && !align_face(gap,face,settings) && !align_face({},face,settings) &&
          gap[0].pose.center == LocalPoint{0,-20,0} && gap[2].pose.center == LocalPoint{20,0,0}, __LINE__);
    return failures != 0;
}
