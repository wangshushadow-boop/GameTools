#pragma once
#include <gametools/building/rigid.hpp>
#include <gametools/math/rotation.hpp>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace gametools::building::detail {

inline math::Quat quat(LocalRotation q) noexcept { return {q[0], q[1], q[2], q[3]}; }

inline bool finite(LocalPoint p) noexcept {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
}

inline double dot(LocalPoint a, LocalPoint b) noexcept {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

inline bool valid_pose(const RigidPose& pose) noexcept {
    const auto [x,y,z,w] = pose.rotation;
    return finite(pose.center) && std::abs(x*x + y*y + z*z + w*w - 1.) <= 1.e-6;
}

inline bool valid_half(LocalPoint half) noexcept {
    return finite(half) && half[0] > 0 && half[1] > 0 && half[2] > 0;
}

inline bool valid_member(const PoseMember& m) noexcept {
    if (!valid_pose(m.pose) || !valid_half(m.half) || !std::isfinite(m.start) || m.start < 0) return false;
    for (const auto& box : m.regions) {
        if (!finite(box.center) || !valid_half(box.half)) return false;
        for (int i = 0; i < 3; ++i)
            if (std::abs(box.center[i])+box.half[i] > m.half[i]+1.e-8) return false;
    }
    return true;
}

struct Bounds {
    LocalPoint low, high;

    explicit Bounds(LocalPoint point) : low(point), high(point) {}
    void include(LocalPoint p, LocalPoint half = {}) noexcept {
        for (int i = 0; i < 3; ++i) {
            low[i] = std::min(low[i], p[i]-half[i]);
            high[i] = std::max(high[i], p[i]+half[i]);
        }
    }
    LocalPoint center() const noexcept {
        return {std::midpoint(low[0],high[0]), std::midpoint(low[1],high[1]), std::midpoint(low[2],high[2])};
    }
};

inline std::optional<LocalPoint> group_center(std::span<const PoseMember> members) noexcept {
    if (members.empty()) return std::nullopt;
    Bounds centers(members.front().pose.center);
    for (const auto& m : members) {
        if (!valid_member(m)) return std::nullopt;
        centers.include(m.pose.center);
    }
    return centers.center();
}

// 有向盒在各坐标轴上的投影半径为 |R| * half。
inline LocalPoint rotated_half(math::Quat q, LocalPoint half) noexcept {
    LocalPoint result{};
    for (int axis = 0; axis < 3; ++axis) {
        LocalPoint edge{};
        edge[axis] = half[axis];
        const auto projected = math::rotate_unit(q, edge);
        for (int i = 0; i < 3; ++i) result[i] += std::abs(projected[i]);
    }
    return result;
}

} // namespace gametools::building::detail
