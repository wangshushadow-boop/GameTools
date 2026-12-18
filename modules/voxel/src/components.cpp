#include <gametools/voxel/components.hpp>
#include "region.hpp"

namespace gametools::voxel {

ComponentResult label_components(Region region, std::span<const MaterialId> materials,
                                 RegionCoverage coverage) {
    const auto volume = detail::region_volume(region.extent);
    if (!volume || materials.size() > *volume) return {ComponentStatus::InvalidInput};
    if (coverage != RegionCoverage::Complete || materials.size() < *volume) {
        return {ComponentStatus::IncompleteData};
    }
    if (!detail::last_cell(region)) return {ComponentStatus::CoordinateOverflow};

    const auto width = static_cast<std::size_t>(region.extent[0]);
    const auto height = static_cast<std::size_t>(region.extent[1]);
    const auto plane = width * height;
    ComponentResult result{ComponentStatus::Success};
    result.labels.resize(*volume);
    std::vector<std::size_t> pending;
    for (std::size_t seed = 0; seed < *volume; ++seed) {
        if (materials[seed] == 0 || result.labels[seed] != 0) continue;

        // 入栈时标记，保证每个实心格只访问一次。所有片复用同一个栈。
        const auto label = result.sizes.size() + 1;
        const auto visit = [&](std::size_t index) {
            if (materials[index] == 0 || result.labels[index] != 0) return;
            result.labels[index] = label;
            pending.push_back(index);
        };
        visit(seed);
        std::size_t count = 0;
        while (!pending.empty()) {
            const auto index = pending.back();
            pending.pop_back();
            ++count;

            // 先检查所在行、层的边界，再用局部下标移动，无需对世界坐标加减一。
            const auto x = index % width;
            const auto y = index / width % height;
            if (x > 0) visit(index - 1);
            if (x + 1 < width) visit(index + 1);
            if (y > 0) visit(index - width);
            if (y + 1 < height) visit(index + width);
            if (index >= plane) visit(index - plane);
            if (index < *volume - plane) visit(index + plane);
        }
        result.sizes.push_back(count);
    }
    return result;
}

} // namespace gametools::voxel
