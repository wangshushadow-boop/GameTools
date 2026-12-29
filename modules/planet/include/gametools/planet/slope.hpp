#pragma once
#include <gametools/planet/grid.hpp>

namespace gametools::planet {

struct DownhillEdge {
    std::uint32_t neighbor;
    double grade;    // 正高差除以基准球短弧长，无量纲。
    double length_m;
};

struct VertexSlope {
    double max_grade{};                   // 所有邻边的最大绝对坡度，包含上坡。
    std::optional<DownhillEdge> downhill; // 最陡下降边。平地和局部最低点为空。
};

// 高程和结果均按球网顶点编号排列。等坡优先选编号较小的邻点。
[[nodiscard]] std::optional<std::vector<VertexSlope>> vertex_slopes(
    const SphereGrid& grid, double radius_m, std::span<const double> heights_m);

} // namespace gametools::planet
