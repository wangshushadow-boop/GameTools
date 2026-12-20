#include <gametools/voxel/edit.hpp>
#include "region.hpp"
#include <algorithm>
#include <utility>

namespace gametools::voxel {

EditResult plan_edits(Region region, std::span<const MaterialId> materials,
                      std::span<const CellEdit> edits, std::int64_t chunk_size) {
    if (chunk_size <= 0) return {EditStatus::InvalidInput};
    if (detail::region_volume(region.extent) != materials.size()) return {EditStatus::InvalidInput};
    const auto last = detail::last_cell(region);
    if (!last) return {EditStatus::CoordinateOverflow};
    for (const auto& edit : edits) {
        if (!detail::contains_cell(region, *last, edit.cell)) return {EditStatus::OutOfBounds};
    }
    if (edits.empty()) return {EditStatus::Success};

    // 合并相同写入后，同格仍有多项就存在冲突。此时不能提前丢弃与原值相同的写入。
    std::vector<CellEdit> ordered(edits.begin(), edits.end());
    std::ranges::sort(ordered, {}, &CellEdit::cell);
    ordered.erase(std::unique(ordered.begin(), ordered.end()), ordered.end());
    if (std::ranges::adjacent_find(ordered, {}, &CellEdit::cell) != ordered.end()) {
        return {EditStatus::ConflictingWrites};
    }
    std::erase_if(ordered, [&](const CellEdit& edit) {
        return materials[detail::cell_index(region, edit.cell)] == edit.material;
    });
    if (ordered.empty()) return {EditStatus::Success};

    EditResult result{EditStatus::Success};
    std::vector<Coord> cells;
    cells.reserve(ordered.size());
    result.changes.reserve(ordered.size());
    for (const auto& [cell, material] : ordered) {
        cells.push_back(cell);
        result.changes.push_back({cell, materials[detail::cell_index(region, cell)], material});
    }
    auto chunks = affected_chunks(cells, chunk_size);
    if (!chunks) return {EditStatus::CoordinateOverflow};
    result.chunks = std::move(*chunks);
    return result;
}

EditResult apply_edits(Region region, std::span<MaterialId> materials,
                       std::span<const CellEdit> edits, std::int64_t chunk_size) {
    auto result = plan_edits(region, materials, edits, chunk_size);
    if (result.status == EditStatus::Success) {
        for (const auto& change : result.changes) {
            materials[detail::cell_index(region, change.cell)] = change.after;
        }
    }
    return result;
}

} // namespace gametools::voxel
