#pragma once
#include <gametools/math/geometry.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace gametools::math {

using GridKey = std::array<std::int64_t, 3>;

struct GridRange {
    GridKey min, max; // 三轴均含两端。

    bool operator==(const GridRange&) const = default;
};

struct GridHit {
    GridKey key;
    double distance_squared; // 球心到块闭盒的最短距离平方。

    bool operator==(const GridHit&) const = default;
};

// 原点为格网顶点。查询盒各侧外扩 margin 后与边长为 edge 的块相交，含面、棱、角接触。
[[nodiscard]] std::optional<GridRange> grid_range(const Aabb& bounds, double edge, double margin = 0) noexcept;

// 按 X、Y、Z 字典序覆盖写入与闭球相交的块。预算限制外接盒候选数，拒绝时保持 hits 不变。
[[nodiscard]] bool query_grid_sphere(std::array<double, 3> center, double radius, double edge,
                                     std::size_t max_candidates, std::vector<GridHit>& hits);

} // namespace gametools::math
