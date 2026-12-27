#include <gametools/voxel/boxes.hpp>
#include "region.hpp"
#include <algorithm>

namespace gametools::voxel {

// 外层已验证完整区域。非零材料只在回填的临时数组上写入，遇重叠时整份丢弃。
static std::optional<std::size_t> write_box(const Region& region, const Coord& last,
    std::span<MaterialId> cells, const Region& box, MaterialId material) noexcept {
    if (!detail::region_volume(box.extent)) return std::nullopt;
    const auto end = detail::last_cell(box);
    if (!end || !detail::contains_cell(region, last, box.origin) ||
        !detail::contains_cell(region, last, *end)) return std::nullopt;
    const auto row = static_cast<std::size_t>(region.extent[0]);
    const auto plane = row * static_cast<std::size_t>(region.extent[1]);
    const auto start = detail::cell_index(region, box.origin);
    std::size_t changed = 0;
    for (std::int64_t z = 0; z < box.extent[2]; ++z) {
        for (std::int64_t y = 0; y < box.extent[1]; ++y) {
            auto i = start + static_cast<std::size_t>(z)*plane + static_cast<std::size_t>(y)*row;
            for (std::int64_t x = 0; x < box.extent[0]; ++x, ++i) {
                if (material && cells[i]) return std::nullopt;
                changed += cells[i] != material;
                cells[i] = material;
            }
        }
    }
    return changed;
}

std::optional<std::vector<MaterialId>> rasterize_boxes(
    Region region, std::span<const MaterialBox> boxes, std::size_t max_cells) {
    const auto volume = detail::region_volume(region.extent);
    if (!volume || *volume > max_cells || *volume > std::vector<MaterialId>().max_size()) return std::nullopt;
    const auto last = detail::last_cell(region);
    if (!last) return std::nullopt;
    std::vector<MaterialId> cells(*volume);
    for (const auto& [box, material] : boxes) {
        if (!material || !write_box(region, *last, cells, box, material)) return std::nullopt;
    }
    return cells;
}

std::optional<std::size_t> clear_box(Region region, std::span<MaterialId> materials, Region box) noexcept {
    if (detail::region_volume(region.extent) != materials.size()) return std::nullopt;
    const auto last = detail::last_cell(region);
    if (!last) return std::nullopt;
    return write_box(region, *last, materials, box, 0);
}

std::optional<std::vector<MaterialBox>> merge_material_boxes(
    Region region, std::span<const MaterialId> materials) {
    if (detail::region_volume(region.extent) != materials.size() || !detail::last_cell(region))
        return std::nullopt;
    const auto width = static_cast<std::size_t>(region.extent[0]);
    const auto height = static_cast<std::size_t>(region.extent[1]);
    const auto plane = width * height;
    std::vector<MaterialId> remaining(materials.begin(), materials.end());
    std::vector<MaterialBox> boxes;
    for (std::size_t first = 0; first < remaining.size(); ++first) {
        const auto material = remaining[first];
        if (!material) continue;
        const auto x = first % width, y = first / width % height, z = first / plane;
        std::size_t dx = 1, dy = 1, dz = 1;
        while (x+dx < width && remaining[first+dx] == material) ++dx;
        // 只有完整的下一行或下一层都匹配才能扩张，已取走的格与孔洞都阻止合并。
        const auto matches = [&](std::size_t start, std::size_t rows) {
            for (std::size_t r = 0; r < rows; ++r)
                for (std::size_t c = 0; c < dx; ++c)
                    if (remaining[start+r*width+c] != material) return false;
            return true;
        };
        while (y+dy < height && matches(first+dy*width, 1)) ++dy;
        while (z+dz < remaining.size()/plane && matches(first+dz*plane, dy)) ++dz;
        for (std::size_t k = 0; k < dz; ++k)
            for (std::size_t j = 0; j < dy; ++j)
                std::fill_n(remaining.data()+first+k*plane+j*width, dx, MaterialId{});
        const Coord origin{region.origin[0]+std::int64_t(x), region.origin[1]+std::int64_t(y),
                           region.origin[2]+std::int64_t(z)};
        boxes.push_back({{origin, {std::int64_t(dx), std::int64_t(dy), std::int64_t(dz)}}, material});
    }
    return boxes;
}

} // namespace gametools::voxel
