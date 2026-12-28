#include <gametools/building/anchors.hpp>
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

// 两条切轴互相独立。中段跟随命中点，外段展开到只搭一格，再吸向中心、齐边或端点。
double slide(double hit, double host, double held, const FaceAlignment& settings) noexcept {
    const double reach = host + held - 2*std::min({settings.pitch*.5, host, held});
    const double start = std::max(host*.5, host-held);
    double distance = std::abs(hit);
    if (reach > host && distance > start)
        distance = start + (reach-start)*((distance-start)/(host-start));
    const double flush = std::abs(host-held);
    const double key = distance*2 <= flush ? 0 : distance*2 <= reach+flush ? flush : reach;
    if (std::abs(distance-key) <= settings.snap_radius) distance = key;
    return std::copysign(std::min(distance, reach), hit);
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

std::optional<LocalPoint> align_face(std::span<const PoseMember> members, const MountFace& face,
                                     FaceAlignment settings) noexcept {
    if (members.empty() || !detail::valid_pose(face.host) || !detail::valid_half(face.half) ||
        !face.side || face.side < -3 || face.side > 3 || !detail::finite(face.hit) || !detail::finite(face.seat) ||
        !std::isfinite(settings.pitch) || settings.pitch <= 0 ||
        !std::isfinite(settings.snap_radius) || settings.snap_radius < 0 ||
        !std::isfinite(settings.tolerance) || settings.tolerance < 0 ||
        !std::isfinite(settings.grid_epsilon) || settings.grid_epsilon < 0 ||
        !std::isfinite(settings.score_epsilon) || settings.score_epsilon < 0) return std::nullopt;

    // 先在宿主局部轴上投影整组，不让组的原点或成员顺序决定抓点。
    const auto axes = quat(face.host.rotation);
    const auto inverse = math::conjugate(axes);
    detail::Bounds bounds(rotate_unit(inverse, members.front().pose.center));
    for (const auto& m : members) {
        if (!detail::valid_member(m)) return std::nullopt;
        const auto q = math::multiply(inverse, quat(m.pose.rotation));
        bounds.include(rotate_unit(inverse, m.pose.center), detail::rotated_half(q, m.half));
    }
    if (!detail::finite(bounds.low) || !detail::finite(bounds.high)) return std::nullopt;
    const int depth = std::abs(face.side)-1;
    const auto inward = face_normal(-face.side);
    const double limit = face.side > 0 ? -bounds.low[depth] : bounds.high[depth];
    auto grip = bounds.center();
    for (int i = 0; i < 3; ++i) {
        if (i == depth) continue;
        const double half = (bounds.high[i]-bounds.low[i])*.5;
        grip[i] += face.seat[i] - slide(face.hit[i], face.half[i], half, settings);
    }
    if (!detail::finite(grip)) return std::nullopt;

    // 只在最外层实体上取合法接点。每个成员直接投到最近格，组合空洞不提供支撑。
    double best = std::numeric_limits<double>::infinity();
    LocalPoint pin{};
    for (const auto& m : members) {
        const auto center = rotate_unit(inverse, m.pose.center);
        const auto q = math::multiply(inverse, quat(m.pose.rotation));
        const auto local = rotate_unit(math::conjugate(q), inward);
        if (detail::dot(center, inward) + projected_radius(local, m.half) < limit-settings.tolerance) continue;
        const int side = std::abs(local[2]) < 1.e-6 ? primary_side(local) : (local[2] > 0 ? 3 : -3);
        const auto row = face_anchors(m.half, m.start, side, settings.pitch, settings.grid_epsilon);
        if (!row) return std::nullopt;
        const auto anchor = settings.first_anchor ? row->first :
            row->nearest(rotate_unit(math::conjugate(q), subtract(grip, center))[2]);
        const auto candidate = add(center, rotate_unit(q, anchor));
        auto delta = subtract(candidate, grip);
        delta[depth] = 0;
        const double score = detail::dot(delta, delta);
        if (!std::isfinite(score)) return std::nullopt;
        if (score >= best-settings.score_epsilon) continue;
        best = score;
        pin = candidate;
        if (settings.first_anchor) break;
    }
    if (!std::isfinite(best)) return std::nullopt;
    const auto offset = add(face.host.center, rotate_unit(axes, subtract(face.seat, pin)));
    if (!detail::finite(offset)) return std::nullopt;
    return offset;
}

std::optional<std::size_t> support_member(std::span<const PoseMember> members, LocalPoint normal,
                                          double tolerance) noexcept {
    if (!detail::finite(normal) || std::abs(detail::dot(normal, normal)-1.) > 1.e-6 ||
        !std::isfinite(tolerance) || tolerance < 0) return std::nullopt;
    const auto middle = detail::group_center(members);
    if (!middle) return std::nullopt;
    std::size_t pivot = 0;
    double nearest = std::numeric_limits<double>::infinity(), best = nearest;
    for (std::size_t i = 0; i < members.size(); ++i) {
        const auto& m = members[i];
        const auto local = rotate_unit(math::conjugate(quat(m.pose.rotation)), normal);
        const double gap = detail::dot(m.pose.center, normal) - projected_radius(local, m.half);
        const auto delta = subtract(m.pose.center, *middle);
        const double distance = detail::dot(delta, delta);
        if (!std::isfinite(gap) || !std::isfinite(distance)) return std::nullopt;
        if (gap < nearest-tolerance || (std::abs(gap-nearest) <= tolerance && distance < best)) {
            nearest = gap;
            best = distance;
            pivot = i;
        }
    }
    return pivot;
}

} // namespace gametools::building
