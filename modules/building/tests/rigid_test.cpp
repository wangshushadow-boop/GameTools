#include <gametools/building/anchors.hpp>
#include <gametools/building/rigid.hpp>
#include <bit>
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
    constexpr FaceAlignment settings{20, 12.5, .001, 1.e-8, false, 1.e-8};
    constexpr std::array<std::uint8_t, 24> order{
        0,2,5,1,3,4,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23};
    constexpr std::array cube{PoseMember{{}, {10,10,10}}};
    constexpr std::array rod{PoseMember{{}, {10,10,50}}};
    const auto mask = [&](const auto& parts) { return distinct_poses(parts, order, settings.tolerance); };
    check(mask(cube) == 1 && mask(rod) == (1u | 1u<<2 | 1u<<5), __LINE__);
    auto directed = rod;
    directed[0].directed = true;
    check(std::popcount(mask(directed)) == 6, __LINE__);

    // 三根横梁拼成平板，整体平移不增加姿态。单侧换材和有向接口分别打破一组对称。
    std::array plate{rod[0], rod[0], rod[0]};
    for (int i = 0; i < 3; ++i) plate[i].pose = {{50,20.*i,10}, {0,h,0,h}};
    check(std::popcount(mask(plate)) == 6 && support_member(plate,{0,0,1},.001) == 1, __LINE__);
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
    auto first = settings;
    first.first_anchor = true;
    check(align_face(rod,face,first) == LocalPoint{20,0,40}, __LINE__);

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
    check(support_member(gap,{-1,0,0},0) == 2 && !support_member(gap,{},0), __LINE__);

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
