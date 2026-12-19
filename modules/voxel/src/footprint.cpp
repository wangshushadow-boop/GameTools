#include <gametools/voxel/footprint.hpp>
#include "region.hpp"
#include <algorithm>
#include <limits>

namespace gametools::voxel {

FootprintResult collect_cells(Region region, Footprint footprint, std::size_t max_cells) {
    using Status = FootprintStatus;
    if (!detail::region_volume(region.extent)) return {Status::InvalidInput};
    const auto last = detail::last_cell(region);
    if (!last) return {Status::CoordinateOverflow};

    // 先把闭包围盒裁到可表示范围和目标区域内，再求距离。每轴差值至多 UINT32_MAX。
    Coord first = region.origin, end = *last;
    for (std::size_t axis = 0; axis < first.size(); ++axis) {
        const auto center = footprint.center[axis];
        const std::int64_t reach = axis == 1 ? footprint.half_height.value_or(footprint.radius) : footprint.radius;
        if (center >= std::numeric_limits<std::int64_t>::min() + reach)
            first[axis] = std::max(first[axis], center - reach);
        if (center <= std::numeric_limits<std::int64_t>::max() - reach)
            end[axis] = std::min(end[axis], center + reach);
        if (first[axis] > end[axis]) return {Status::Success};
    }

    const auto contains = [&](const Coord& cell) {
        std::uint64_t budget = std::uint64_t{footprint.radius} * footprint.radius;
        for (std::size_t axis = 0; axis < cell.size(); ++axis) {
            if (axis == 1 && footprint.half_height) continue;
            const auto diff = cell[axis] - footprint.center[axis];
            const auto distance = static_cast<std::uint64_t>(diff < 0 ? -diff : diff);
            if (distance * distance > budget) return false;
            budget -= distance * distance;
        }
        return true;
    };

    FootprintResult result{Status::Success};
    // 在末格自增前退出，允许坐标恰好等于 INT64_MAX。
    for (auto x = first[0];; ++x) {
        for (auto y = first[1];; ++y) {
            for (auto z = first[2];; ++z) {
                ++result.visited;
                const Coord cell{x, y, z};
                if (contains(cell)) {
                    if (result.cells.size() == max_cells) return {Status::LimitExceeded, {}, result.visited};
                    result.cells.push_back(cell);
                }
                if (z == end[2]) break;
            }
            if (y == end[1]) break;
        }
        if (x == end[0]) break;
    }
    return result;
}

} // namespace gametools::voxel
