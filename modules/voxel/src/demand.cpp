#include <gametools/voxel/demand.hpp>

namespace gametools::voxel {

std::optional<ChunkBands> ChunkBands::make(double core, double active, double preload, double cache) noexcept {
    if (!(0 <= core && core <= active && active <= preload && preload <= cache)) return std::nullopt;
    // 与闭球格网查询一致，正半径平方必须可以正规表示。
    ChunkBands result;
    const auto square = [](double radius, double& out) {
        out = radius * radius;
        return radius == 0 || std::isnormal(out);
    };
    if (!square(core, result.core_squared) || !square(active, result.active_squared) ||
        !square(preload, result.preload_squared) || !square(cache, result.cache_squared)) return std::nullopt;
    return result;
}

} // namespace gametools::voxel
