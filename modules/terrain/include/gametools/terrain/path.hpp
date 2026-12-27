#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace gametools::terrain {

using Point = std::array<double, 3>;

struct PathHit {
    double distance; // 到三维折线的直线距离，单位米。
    Point closest;   // 与查询点同一坐标系下的最近点。
    std::size_t segment; // 线段起点下标。
    double t; // 在该段上的线性比例，范围 [0, 1]。
};

// 单点路径的 segment 和 t 均为零。允许重复点，等距时优先较小段号、较小 t。
// 空路径、非有限输入或距离平方、投影无法表示时返回空值。
[[nodiscard]] std::optional<PathHit> closest_on_path(Point position, std::span<const Point> path) noexcept;

} // namespace gametools::terrain
