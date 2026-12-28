#include "rigid_math.hpp"
#include <algorithm>
#include <limits>

namespace gametools::building {
namespace {

using detail::quat;
using math::rotate_unit;

LocalPoint add(LocalPoint a, LocalPoint b) noexcept {
    return {a[0]+b[0], a[1]+b[1], a[2]+b[2]};
}

LocalPoint subtract(LocalPoint a, LocalPoint b) noexcept {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}

bool valid_grip(LocalPoint p) noexcept {
    return std::abs(p[0]) <= 1. && std::abs(p[1]) <= 1. && std::abs(p[2]) <= 1.;
}

bool unit(LocalPoint p) noexcept {
    return std::abs(detail::dot(p,p)-1.) <= 1.e-6;
}

LocalPoint tangent(LocalPoint p, LocalPoint normal) noexcept {
    const double depth = detail::dot(p,normal);
    for (int i = 0; i < 3; ++i) p[i] -= depth*normal[i];
    return p;
}

// 同一组实体可投到宿主轴求接触，也可投回原稿轴记录抓点。原稿原点无须落在实体上。
struct GroupFrame {
    math::Quat rotation;
    LocalPoint center, half;

    LocalPoint position(LocalPoint grip) const noexcept {
        for (int i = 0; i < 3; ++i) grip[i] = center[i] + grip[i]*half[i];
        return rotate_unit(rotation,grip);
    }
    Grip locate(LocalPoint position) const noexcept {
        auto point = subtract(rotate_unit(math::conjugate(rotation),position),center);
        for (int i = 0; i < 3; ++i) point[i] = std::clamp(point[i]/half[i],-1.,1.);
        return {point,half};
    }
};

std::optional<GroupFrame> project_group(std::span<const PoseMember> members, LocalRotation rotation) noexcept {
    if (members.empty() || !detail::valid_pose({{},rotation})) return std::nullopt;
    const auto inverse = math::conjugate(quat(rotation));
    detail::Bounds bounds(rotate_unit(inverse,members.front().pose.center));
    for (const auto& m : members) {
        if (!detail::valid_member(m)) return std::nullopt;
        const auto q = math::multiply(inverse,quat(m.pose.rotation));
        bounds.include(rotate_unit(inverse,m.pose.center),detail::rotated_half(q,m.half));
    }
    const auto center = bounds.center(), half = subtract(bounds.high,center);
    if (!detail::finite(center) || !detail::valid_half(half)) return std::nullopt;
    return GroupFrame{quat(rotation),center,half};
}

// 两条切轴互相独立。中段跟随命中点，外段展开到只搭一格，再吸向中心、齐边或端点。
double slide(double hit, double host, double held, bool joined, const FaceAlignment& settings) noexcept {
    const double reach = host + held - 2*std::min({settings.pitch*.5, host, held});
    double distance = std::min(std::abs(hit), host);
    if (!joined && reach > host) {
        // 一格宽的窄面也要留出稳定的居中和两端区，中间随光标单调过渡。
        const double start = slide_start(host,settings.pitch);
        if (host <= settings.pitch*.5)
            distance = reach*std::clamp((distance-start)/(host-2*start), 0., 1.);
        else {
            const double from = std::max(start,host-held);
            if (distance > from) distance = from + (reach-from)*((distance-from)/(host-from));
        }
    }
    const double flush = std::abs(host-held);
    const double key = distance*2 <= flush ? 0 : distance*2 <= reach+flush ? flush : reach;
    if ((!joined || key <= host) && std::abs(distance-key) <= settings.snap_radius) distance = key;
    return std::copysign(std::min(distance, reach), hit);
}

// 只需比较投影两侧的格点。半格分界处保留两侧，由整组的排序规则打破平局。
template<class Visit>
void bracket(const AnchorRow& row, double z, Visit visit) {
    if (row.count == 1 || z <= row.first[2]) return visit(row.first);
    const double index = (z-row.first[2])/row.pitch;
    if (index >= row.count-1) return visit(row.at(row.count-1));
    if (!std::isfinite(index)) return;
    const auto i = static_cast<std::int32_t>(index);
    visit(row.at(i));
    visit(row.at(i+1));
}

// 两列等距接点的最近对。固定任一列的端点时直接向另一列投影。
// 内部最优点在两个格号的和、差方向上均不能再靠近。两方向正交，故其格号
// 离连续交点各不超过一格。平行时两列格距相同，等效接点直接取光标附近。
template<class Visit>
void project_row(const AnchorRow& host, double hit_z, int depth, LocalPoint a, LocalPoint b, Visit visit) {
    const int across = 1-depth; // 宿主格列沿 Z，另一切轴为 X 或 Y。
    const auto axis = subtract(b,a);
    if (axis[across] == 0.) {
        const auto [lo,hi] = std::minmax(a[2],b[2]);
        return bracket(host,std::clamp(hit_z,lo,hi),visit);
    }
    visit(host.nearest(hit_z)); // 近乎平行时也可在浮点容差内优先鼠标附近。
    bracket(host,a[2],visit);
    bracket(host,b[2],visit);
    visit(host.first);
    visit(host.at(host.count-1));
    bracket(host,a[2] + (host.first[across]-a[across]) * axis[2] / axis[across],visit);
}

double projected_radius(LocalPoint local_normal, LocalPoint half) noexcept {
    for (auto& v : local_normal) v = std::abs(v);
    return detail::dot(local_normal, half);
}

} // namespace

std::optional<RigidPose> transform_pose(const RigidPose& member, const RigidPose& frame, bool mirror_y) noexcept {
    if (!detail::valid_pose(member) || !detail::valid_pose(frame)) return std::nullopt;
    auto center = member.center;
    auto rotation = quat(member.rotation);
    if (mirror_y) {
        center[1] = -center[1];
        rotation = math::mirror_y(rotation);
    }
    const auto spin = quat(frame.rotation);
    center = add(frame.center, rotate_unit(spin, center));
    if (!detail::finite(center)) return std::nullopt;
    const auto q = math::multiply(spin, rotation);
    return RigidPose{center, {q.x, q.y, q.z, q.w}};
}

LocalPoint slide_grip(Grip grip, LocalPoint delta, LocalPoint normal) noexcept {
    if (!valid_grip(grip.point) || !detail::valid_half(grip.half) || !detail::finite(delta) ||
        !unit(normal)) return grip.point;
    const auto move = tangent(delta,normal);
    if (!detail::finite(move)) return grip.point;
    for (int i = 0; i < 3; ++i)
        grip.point[i] = std::clamp(grip.point[i] - move[i]/grip.half[i],-1.,1.);
    return grip.point;
}

std::optional<LocalPoint> align_face(std::span<const PoseMember> members, const MountFace& face,
                                     FaceAlignment settings, LocalPoint* matched_seat, Grip* matched_grip) noexcept {
    if (members.empty() || !detail::valid_pose(face.host) || !detail::valid_half(face.half) ||
        !face.side || face.side < -3 || face.side > 3 || !detail::finite(face.hit) || !detail::finite(face.seat) ||
        !std::isfinite(settings.pitch) || settings.pitch <= 0 ||
        !std::isfinite(settings.snap_radius) || settings.snap_radius < 0 ||
        !std::isfinite(settings.tolerance) || settings.tolerance < 0 ||
        !std::isfinite(settings.grid_epsilon) || settings.grid_epsilon < 0 ||
        !std::isfinite(settings.score_epsilon) || settings.score_epsilon < 0 ||
        !detail::valid_pose({{},settings.rotation}) || (settings.grip && !valid_grip(*settings.grip))) return std::nullopt;
    const int depth = std::abs(face.side)-1;
    if (const auto* r = face.row; r && (!face.seats.empty() || r->count <= 0 || r->pitch != settings.pitch ||
        (depth == 2 && r->count > 1) || !detail::finite(r->first) || !detail::finite(r->at(r->count-1))))
        return std::nullopt;
    for (const auto& seat : face.seats)
        if (!detail::finite(seat)) return std::nullopt;

    // 先在宿主局部轴上投影整组，不让组的原点或成员顺序决定抓点。
    const auto host = project_group(members,face.host.rotation);
    if (!host) return std::nullopt;
    const auto axes = host->rotation;
    const auto inverse = math::conjugate(axes);
    std::optional<GroupFrame> local;
    LocalPoint requested{};
    if (settings.grip || matched_grip) {
        local = settings.rotation == face.host.rotation ? host : project_group(members,settings.rotation);
        if (!local) return std::nullopt;
        if (settings.grip) requested = rotate_unit(inverse,local->position(*settings.grip));
    }
    const auto inward = face_normal(-face.side);
    const auto middle = host->center;
    const double limit = detail::dot(middle,inward)+host->half[depth];
    // 先由连续命中点确定期望平移。宿主格点切换不改变目标，也不剔除上一格的合法解。
    LocalPoint target{};
    for (int i = 0; i < 3; ++i) {
        if (i == depth) continue;
        target[i] = slide(face.hit[i], face.half[i], host->half[i], face.joined[i], settings) - middle[i];
    }
    if (!detail::finite(target)) return std::nullopt;

    const auto cursor = subtract(face.hit,middle);
    const auto error = [depth](LocalPoint a, LocalPoint b) {
        auto delta = subtract(a,b);
        delta[depth] = 0;
        return detail::dot(delta,delta);
    };
    double best = std::numeric_limits<double>::infinity(), nearest = best, contact = best;
    double grip_error = best;
    LocalPoint chosen{}, held_pin{};
    const auto consider = [&](LocalPoint seat, LocalPoint pin) {
        const auto move = subtract(seat,pin);
        const double score = error(move,target), eps = settings.score_epsilon;
        if (!std::isfinite(score) || score > best+eps) return;
        // 关键位置正好跨两格时，先让整体跟随光标；仅余接点选择时才比较接点距离。
        const double distance = error(move,cursor), gap = error(seat,face.hit);
        if (!std::isfinite(distance) || !std::isfinite(gap)) return;
        if (score >= best-eps && (distance > nearest+eps || (distance >= nearest-eps && gap >= contact))) return;
        best = score;
        nearest = distance;
        contact = gap;
        chosen = seat;
        if (!settings.grip) held_pin = pin;
    };
    // 只在最外层实体上取合法接点，组合空洞不提供支撑。
    for (const auto& m : members) {
        const auto center = rotate_unit(inverse, m.pose.center);
        const auto q = math::multiply(inverse, quat(m.pose.rotation));
        const auto normal = rotate_unit(math::conjugate(q), inward);
        if (detail::dot(center, inward) + projected_radius(normal, m.half) < limit-settings.tolerance) continue;
        const int side = std::abs(normal[2]) < 1.e-6 ? primary_side(normal) : (normal[2] > 0 ? 3 : -3);
        const auto row = face_anchors(m.half, m.start, side, settings.pitch, settings.grid_epsilon);
        if (!row) return std::nullopt;
        const auto pin = [&](LocalPoint p) { return add(center,rotate_unit(q,p)); };
        const auto pins = [&](LocalPoint delta, auto visit) {
            delta[depth] = 0;
            const double z = rotate_unit(math::conjugate(q),delta)[2];
            bracket(*row,z,[&](LocalPoint p) { visit(pin(p)); });
        };
        // 宿主接点始终由同一次自动求解选出。手调只另选待放组上的抓点，不会推走宿主接点。
        if (settings.grip) pins(subtract(requested,center),[&](LocalPoint p) {
            const double score = error(p,requested);
            if (score < grip_error-settings.score_epsilon) {
                grip_error = score;
                held_pin = p;
            }
        });
        const auto projected = add(center,target);
        const auto visit = [&](LocalPoint seat) {
            pins(subtract(seat,projected),[&](LocalPoint p) { consider(seat,p); });
        };
        if (face.row && face.row->count > 1) {
            project_row(*face.row,face.hit[2],depth,add(target,pin(row->first)),
                        add(target,pin(row->at(row->count-1))),visit);
        } else if (!face.seats.empty()) {
            for (const auto& seat : face.seats) visit(seat);
        } else visit(face.row ? face.row->first : face.seat);
    }
    if (!std::isfinite(best) || (settings.grip && !std::isfinite(grip_error))) return std::nullopt;
    const auto offset = add(face.host.center,rotate_unit(axes,subtract(chosen,held_pin)));
    if (!detail::finite(offset)) return std::nullopt;
    if (matched_grip) *matched_grip = local->locate(rotate_unit(axes,held_pin));
    if (matched_seat) *matched_seat = chosen;
    return offset;
}

std::optional<GroundGrip> ground_grip(std::span<const PoseMember> members, LocalPoint normal,
                                     double tolerance, LocalRotation rotation,
                                     std::optional<LocalPoint> grip) noexcept {
    if (!unit(normal) || !std::isfinite(tolerance) ||
        tolerance < 0 || (grip && !valid_grip(*grip))) return std::nullopt;
    const auto frame = project_group(members,rotation);
    if (!frame) return std::nullopt;
    const auto target = frame->position(grip.value_or(LocalPoint{}));
    GroundGrip result{};
    double nearest = std::numeric_limits<double>::infinity(), best = nearest;
    for (std::size_t i = 0; i < members.size(); ++i) {
        const auto& m = members[i];
        const auto axes = quat(m.pose.rotation), inverse = math::conjugate(axes);
        const double gap = detail::dot(m.pose.center,normal) - projected_radius(rotate_unit(inverse,normal),m.half);
        if (gap > nearest+tolerance) continue;
        // 地面没有锚格。把手调位置夹回实体，组合留空处不会凭空生成支撑点。
        LocalPoint offset{};
        if (grip) {
            offset = rotate_unit(inverse,subtract(target,m.pose.center));
            for (int k = 0; k < 3; ++k) offset[k] = std::clamp(offset[k],-m.half[k],m.half[k]);
            offset = rotate_unit(axes,offset);
        }
        const auto point = add(m.pose.center,offset);
        const auto delta = subtract(point,target);
        const double distance = detail::dot(delta,delta);
        if (!std::isfinite(gap) || !std::isfinite(distance)) return std::nullopt;
        if (gap < nearest-tolerance || distance < best) {
            nearest = gap;
            best = distance;
            result = {i,tangent(offset,normal),frame->locate(point)};
        }
    }
    if (!std::isfinite(best)) return std::nullopt;
    return result;
}

} // namespace gametools::building
