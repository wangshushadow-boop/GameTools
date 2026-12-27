#pragma once
#include <gametools/planet/sphere.hpp>
#include <cmath>
#include <limits>

namespace gametools::planet::detail {

// 单位向量近乎平行时，舍入误差会影响平面法向。
inline constexpr double parallel_limit = 32 * std::numeric_limits<double>::epsilon();

inline Point add(Point a, Point b) noexcept {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

inline Point subtract(Point a, Point b) noexcept {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline Point scale(Point a, double s) noexcept {
    return {a[0] * s, a[1] * s, a[2] * s};
}

inline double dot(Point a, Point b) noexcept {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline Point cross(Point a, Point b) noexcept {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// 只对已缩放的方向和网格向量使用。
inline double length(Point a) noexcept {
    return std::sqrt(dot(a, a));
}

inline double angle(Point a, Point b) noexcept {
    // 两方向很近时，叉积的平方可能下溢，但角度和换算后的弧长仍可表示。
    const auto [x, y, z] = cross(a, b);
    return std::atan2(std::hypot(x, y, z), dot(a, b));
}

} // namespace gametools::planet::detail
