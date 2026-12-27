#pragma once
#include <gametools/destruction/load.hpp>

namespace gametools::destruction::detail {

// D3 收集最优路径时已经知道三项下标，独立分载则按 ID 查找。
struct PathIndex { std::size_t up, down, edge; };

struct LoadWorkspace {
    [[nodiscard]] std::size_t reserved_bytes() const noexcept;
    // 仅同一张已校验的图提供路径下标。独立输入和分支对照均按编号校验、查找。
    [[nodiscard]] LoadResult solve(const StabilityResult& stability, const std::vector<NodeLoad>& loads,
                                   const std::vector<EdgeCapacity>& capacities, const std::vector<PathIndex>* indices = nullptr);

private:
    struct Link { std::size_t parent, edge, next; };
    struct Row { std::size_t first, count, next; };
    std::vector<Link> links;
    std::vector<Row> rows;
    std::vector<std::size_t> levels;
};

} // namespace gametools::destruction::detail
