#pragma once
#include <gametools/planet/sphere.hpp>
#include <gametools/math/vector_ops.hpp>
#include <limits>

namespace gametools::planet::detail {

// 单位向量近乎平行时，舍入误差会影响平面法向。
inline constexpr double parallel_limit = 32 * std::numeric_limits<double>::epsilon();

using namespace math::vector_ops;

inline double angle(Point a, Point b) noexcept {
    // 两方向很近时，叉积的平方可能下溢，但角度和换算后的弧长仍可表示。
    const auto [x, y, z] = cross(a, b);
    return std::atan2(std::hypot(x, y, z), dot(a, b));
}

} // namespace gametools::planet::detail
