#pragma once
#include <gametools/math/geometry.hpp>
#include <gametools/math/space.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace gametools::math {

using GridKey = std::array<std::int64_t, 3>;

struct GridRange {
    GridKey min, max; // 三轴均含两端。

    // 按轴检查枚举预算。空区间为零，超预算时返回空值。
    [[nodiscard]] std::optional<std::size_t> cell_count(std::size_t limit) const noexcept;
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

// 将以原点为格网顶点的单元裁到 bounds，只保留整体落在刀盒内的部分，再合并相邻盒。
// cutter 的中心在格网坐标系中，尺寸沿刀盒自身轴，cutter_to_local 把刀盒轴旋到格网轴。
// 无命中返回空列表。输入非法或外接区域候选格数超出 max_cells 时返回空值。
[[nodiscard]] std::optional<std::vector<Aabb>> enclosed_grid_boxes(const Aabb& bounds, const Aabb& cutter,
                                                                  Quat cutter_to_local, double step,
                                                                  std::size_t max_cells);

// 沿起始平面内的线段扫过圆柱。轴向内部归一化，终点投影到经过起点的垂直截面。
// 起终点重合即为单个圆柱。半径和深度必须为正。
struct CylinderSweep {
    std::array<double, 3> start{}, end{}, axis{};
    double radius = 0, depth = 0;

    [[nodiscard]] std::optional<Aabb> bounds() const noexcept;
};

// 按裁到材料边界后的格心取样。半径含边界，轴向区间为 [0, depth)。
// 返回合并后的格盒。无命中返回空列表，参数非法或候选格超出预算返回空值。
[[nodiscard]] std::optional<std::vector<Aabb>> sweep_grid_boxes(const Aabb& bounds, const CylinderSweep& tool,
                                                               double step, std::size_t max_cells);

// 取与球体有正体积交集的格子，边格裁到材料范围。相切不切除，预算同扫掠刀具。
[[nodiscard]] std::optional<std::vector<Aabb>> sphere_grid_boxes(const Aabb& bounds,
    std::array<double,3> center, double radius, double step, std::size_t max_cells);

} // namespace gametools::math
