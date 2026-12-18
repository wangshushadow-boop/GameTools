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

} // namespace gametools::voxel::detail
