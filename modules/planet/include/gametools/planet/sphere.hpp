#pragma once
#include <array>
#include <optional>

namespace gametools::planet {

// 右手系，以星心为原点，距离用米。方向可不归一化，零向量和非有限值无效。
using Point = std::array<double, 3>;

[[nodiscard]] std::optional<Point> radial_direction(Point position) noexcept;
[[nodiscard]] std::optional<double> arc_length(Point from, Point to, double radius) noexcept;

// 以星心为原点的径向闭区间，允许单层球面和实心球。
struct RadialRange {
    double inner, outer;

    [[nodiscard]] bool valid() const noexcept;
    // 采样闭盒与球壳的保守相交判定。相切时保留，无效输入返回空值。
    [[nodiscard]] std::optional<bool> intersects_box(Point min, Point max) const noexcept;
};

struct LocalFrame {
    Point origin;
    Point right;
    Point up;
    Point back; // 局部 +Z，前方为 −Z。

    [[nodiscard]] std::optional<Point> to_local(Point position) const noexcept;
    [[nodiscard]] std::optional<Point> to_planet(Point local) const noexcept;
};

// up 沿原点的径向。参考前方与径向平行时，选与径向最不平行的坐标轴作参考。
[[nodiscard]] std::optional<LocalFrame> local_frame(
    Point origin, Point forward = {0, 0, -1}) noexcept;

// 穿过 center 且垂直于其径向的平面，在指定射线上相对基准球的高程。
// 射线与平面平行或交点在星心背面时返回空值。
[[nodiscard]] std::optional<double> tangent_height(
    Point direction, Point center, double radius) noexcept;

} // namespace gametools::planet
