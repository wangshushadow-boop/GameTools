#pragma once
#include <gametools/planet/sphere.hpp>
#include <cstddef>
#include <optional>
#include <span>

namespace gametools::planet {

struct PathHit {
    double distance;       // 基准球面上的距离，米。
    Point closest;         // 最近点的单位方向。
    std::size_t segment;   // 线段起点的下标。
    double t;              // 从起点到最近点的弧长占本段弧长的比例。
};

// 相邻方向之间走短弧。等距时取靠前的段，单点路径返回 segment = 0、t = 0。
// 空路径、零方向和对跖段无效。对跖点之间需指定中间方向。
[[nodiscard]] std::optional<PathHit> closest_on_path(
    Point direction, std::span<const Point> path, double radius) noexcept;

struct RadialRange {
    double inner, outer;   // 采样点到星心的距离区间，米。
};

struct PathBounds {
    Point min, max;
};

// 按基准球面半宽和采样径向区间求保守包围盒。路径变宽时传全程最大半宽。
[[nodiscard]] std::optional<PathBounds> path_bounds(
    std::span<const Point> path, double radius, double half_width, RadialRange range) noexcept;

} // namespace gametools::planet
