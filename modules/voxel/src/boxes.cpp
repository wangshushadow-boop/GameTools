#include <gametools/voxel/boxes.hpp>
#include "region.hpp"
#include <algorithm>

namespace gametools::voxel {

static bool contains_box(const Region& region, const Coord& last, const Region& box) noexcept {
    if (!detail::region_volume(box.extent)) return false;
    const auto end = detail::last_cell(box);
    return end && detail::contains_cell(region, last, box.origin) && detail::contains_cell(region, last, *end);
}

// 完整区域和子盒已验证。非零材料只在回填的临时数组上写入，遇重叠时整份丢弃。
template<class Visit>
static bool visit_box(const Region& region, const Region& box, Visit visit) noexcept {
    const auto row = static_cast<std::size_t>(region.extent[0]);
    const auto plane = row * static_cast<std::size_t>(region.extent[1]);
    const auto start = detail::cell_index(region, box.origin);
    for (std::int64_t z = 0; z < box.extent[2]; ++z) {
        for (std::int64_t y = 0; y < box.extent[1]; ++y) {
            auto i = start + static_cast<std::size_t>(z)*plane + static_cast<std::size_t>(y)*row;
            for (std::int64_t x = 0; x < box.extent[0]; ++x, ++i)
                if (!visit(i)) return false;
        }
    }
    return true;
}

static std::optional<std::size_t> write_box(const Region& region, const Coord& last,
    std::span<MaterialId> cells, const Region& box, MaterialId material) noexcept {
    if (!contains_box(region, last, box)) return std::nullopt;
    std::size_t changed = 0;
    if (!visit_box(region, box, [&](std::size_t i) {
        if (material && cells[i]) return false;
        changed += cells[i] != material;
        cells[i] = material;
        return true;
    })) return std::nullopt;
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

// 对材料数组和占据位图采用相同的扫描顺序，仅在副本上清除已取出的盒。
template<class Read, class Clear, class Emit>
static void merge_cells(const Region& region, std::size_t count, Read read, Clear clear, Emit emit) {
    const auto width = static_cast<std::size_t>(region.extent[0]);
    const auto height = static_cast<std::size_t>(region.extent[1]);
    const auto plane = width * height;
    for (std::size_t first = 0; first < count; ++first) {
        const auto material = read(first);
        if (!material) continue;
        const auto x = first % width, y = first / width % height, z = first / plane;
        std::size_t dx = 1, dy = 1, dz = 1;
        while (x+dx < width && read(first+dx) == material) ++dx;
        // 只有完整的下一行或下一层都匹配才能扩张，已取走的格与孔洞都阻止合并。
        const auto matches = [&](std::size_t start, std::size_t rows) {
            for (std::size_t r = 0; r < rows; ++r)
                for (std::size_t c = 0; c < dx; ++c)
                    if (read(start+r*width+c) != material) return false;
            return true;
        };
        while (y+dy < height && matches(first+dy*width, 1)) ++dy;
        while (z+dz < count/plane && matches(first+dz*plane, dy)) ++dz;
        for (std::size_t k = 0; k < dz; ++k)
            for (std::size_t j = 0; j < dy; ++j)
                clear(first+k*plane+j*width, dx);
        const Coord origin{region.origin[0]+std::int64_t(x), region.origin[1]+std::int64_t(y),
                           region.origin[2]+std::int64_t(z)};
        emit(Region{origin, {std::int64_t(dx), std::int64_t(dy), std::int64_t(dz)}}, material);
    }
}

std::optional<std::vector<MaterialBox>> merge_material_boxes(
    Region region, std::span<const MaterialId> materials) {
    if (detail::region_volume(region.extent) != materials.size() || !detail::last_cell(region))
        return std::nullopt;
    std::vector<MaterialId> remaining(materials.begin(), materials.end());
    std::vector<MaterialBox> boxes;
    merge_cells(region, remaining.size(), [&](std::size_t i) { return remaining[i]; },
        [&](std::size_t start, std::size_t length) { std::fill_n(remaining.data()+start, length, MaterialId{}); },
        [&](Region box, MaterialId material) { boxes.push_back({box, material}); });
    return boxes;
}

static std::uint64_t bit(std::size_t i) noexcept {
    return std::uint64_t{1} << (i % 64);
}

bool PackedSolid::valid(std::size_t max_cells) const noexcept {
    const auto count = detail::region_volume(region.extent);
    return count && *count <= max_cells && detail::last_cell(region) &&
        words.size() == (*count-1)/64+1 && (*count % 64 == 0 || (words.back() >> (*count % 64)) == 0);
}

std::optional<PackedSolid> pack_solid(
    Region region, std::span<const Region> boxes, std::size_t max_cells) {
    const auto count = detail::region_volume(region.extent);
    if (!count || *count > max_cells || boxes.size() > *count) return std::nullopt;
    const auto last = detail::last_cell(region);
    if (!last) return std::nullopt;
    PackedSolid solid{region, std::vector<std::uint64_t>((*count-1)/64+1)};
    for (const auto& box : boxes) {
        if (!contains_box(region, *last, box) || !visit_box(region, box, [&](std::size_t i) {
            auto& word = solid.words[i/64];
            if (word & bit(i)) return false;
            word |= bit(i);
            return true;
        })) return std::nullopt;
    }
    return solid;
}

std::optional<std::vector<Region>> unpack_solid(const PackedSolid& solid, std::size_t max_cells) {
    if (!solid.valid(max_cells)) return std::nullopt;
    auto remaining = solid.words;
    std::vector<Region> boxes;
    merge_cells(solid.region, *detail::region_volume(solid.region.extent),
        [&](std::size_t i) { return (remaining[i/64] & bit(i)) != 0; },
        [&](std::size_t start, std::size_t length) {
            for (auto i = start; i < start+length; ++i) remaining[i/64] &= ~bit(i);
        },
        [&](Region box, bool) { boxes.push_back(box); });
    return boxes;
}

std::optional<std::size_t> erase_solid(
    PackedSolid& solid, std::span<const Region> cutters, std::size_t max_cells) noexcept {
    if (!solid.valid(max_cells)) return std::nullopt;
    const auto last = *detail::last_cell(solid.region);
    for (const auto& box : cutters)
        if (!contains_box(solid.region, last, box)) return std::nullopt;
    std::size_t changed = 0;
    for (const auto& box : cutters)
        visit_box(solid.region, box, [&](std::size_t i) {
            auto& word = solid.words[i/64];
            changed += (word & bit(i)) != 0;
            word &= ~bit(i);
            return true;
        });
    return changed;
}

} // namespace gametools::voxel
