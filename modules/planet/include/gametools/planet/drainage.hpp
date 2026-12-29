#pragma once
#include <gametools/planet/grid.hpp>

namespace gametools::planet {

// 每个球面三角形的面积均分给三个顶点，结果单位为平方米。
[[nodiscard]] std::optional<std::vector<double>> vertex_areas(const SphereGrid& grid, double radius_m);

struct Catchment {
    std::int32_t height_mm{};
    bool outflow_only{}; // 只外排区从边界向内分层，不接收普通点的来水。
    std::int64_t runoff_l{};
    double area_m2{}; // 本地面积，须为有限正数。
};

struct Flow {
    std::optional<std::uint32_t> downstream; // 仅出口为空。
    std::int64_t liters{};
    double area_m2{}; // 含本地和所有上游的汇水面积，零产流点也计入。
};

// 按顶点顺序输入和返回。出口须为普通点，产流非负，无法全部汇入或累计溢出时返回空值。
[[nodiscard]] std::optional<std::vector<Flow>>
drainage(const SphereGrid& grid, std::span<const Catchment> cells, std::uint32_t outlet);

} // namespace gametools::planet
