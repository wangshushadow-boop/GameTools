#pragma once
#include <gametools/voxel/edit.hpp>
#include <cstddef>
#include <limits>
#include <utility>

namespace gametools::voxel::detail {

inline std::optional<std::size_t> region_volume(const Coord& extent) noexcept {
    std::size_t volume = 1;
    for (const auto length : extent) {
        if (length <= 0 || std::cmp_greater(length, std::numeric_limits<std::size_t>::max() / volume)) {
            return std::nullopt;
        }
        volume *= static_cast<std::size_t>(length);
    }
    return volume;
}

// 尺寸已由 region_volume 校验。使用闭区间末格，允许最后一个单元位于最大坐标。
inline std::optional<Coord> last_cell(const Region& region) noexcept {
    Coord last;
    for (std::size_t axis = 0; axis < last.size(); ++axis) {
        const auto distance = region.extent[axis] - 1;
        if (region.origin[axis] > std::numeric_limits<std::int64_t>::max() - distance) {
            return std::nullopt;
        }
        last[axis] = region.origin[axis] + distance;
    }
    return last;
}

inline bool contains_cell(const Region& region, const Coord& last, const Coord& cell) noexcept {
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        if (cell[axis] < region.origin[axis] || cell[axis] > last[axis]) return false;
    }
    return true;
}

// 仅在体积、末格和坐标均已校验后调用。此时各轴差值非负，且下标小于区域体积。
inline std::size_t cell_index(const Region& region, const Coord& cell) noexcept {
    const auto x = static_cast<std::size_t>(cell[0] - region.origin[0]);
    const auto y = static_cast<std::size_t>(cell[1] - region.origin[1]);
    const auto z = static_cast<std::size_t>(cell[2] - region.origin[2]);
    return (z * static_cast<std::size_t>(region.extent[1]) + y) * static_cast<std::size_t>(region.extent[0]) + x;
}

} // namespace gametools::voxel::detail
