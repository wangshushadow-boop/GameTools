#pragma once
#include <gametools/terrain/path.hpp>
#include <optional>
#include <span>

namespace gametools::terrain {

// 从中心的 strength 平滑衰减到宽度以外的零。默认返回权重，正负强度分别抬高或压低地表。
[[nodiscard]] std::optional<double> falloff(double distance, double width, double strength = 1) noexcept;

// 星球局部米制坐标。负值为实体，零为边界，正值为空气。星心不采样方向。
[[nodiscard]] std::optional<double> shell_density(Point position, double radius, double height) noexcept;

enum class Brush { Dig, Fill };

struct BrushRange {
    double radius; // 球或胶囊的半径，米，必须为正。
    double band;   // 半径外保留的插值带，米，允许为零。
};

struct BrushBounds {
    Point min, max;
};

// 三维路径的保守包围盒，包含插值带。半径变化时传全程最大半径。
[[nodiscard]] std::optional<BrushBounds> brush_bounds(
    std::span<const Point> path, BrushRange range) noexcept;

// distance 为到三维路径的距离。半径与插值带之和以内执行挖填，超出则原样返回密度。
[[nodiscard]] std::optional<double> apply_brush(
    double density, double distance, BrushRange range, Brush brush) noexcept;

} // namespace gametools::terrain
