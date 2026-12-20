#include <gametools/voxel/cell_damage.hpp>
#include "region.hpp"
#include <algorithm>

namespace gametools::voxel {
namespace {

using Status = CellDamageStatus;

template<class T, class Key>
bool sort_unique(std::vector<T>& entries, Key key) {
    std::ranges::sort(entries, {}, key);
    return std::ranges::adjacent_find(entries, {}, key) == entries.end();
}

} // namespace

CellTargets collect_cell_targets(CellDamageView view, std::span<const Coord> cells) {
    const auto volume = detail::region_volume(view.region.extent);
    if (!volume || view.materials.size() > *volume) return {Status::InvalidInput};
    std::vector<MaterialDurability> rules(view.rules.begin(), view.rules.end());
    std::vector<CellScar> scars(view.scars.begin(), view.scars.end());
    if (!sort_unique(rules, &MaterialDurability::material) || !sort_unique(scars, &CellScar::cell))
        return {Status::InvalidInput};
    for (const auto& rule : rules)
        if (!rule.material || !rule.maximum) return {Status::InvalidInput};
    for (const auto& scar : scars)
        if (!scar.material || !scar.current) return {Status::InvalidInput};
    if (view.coverage != RegionCoverage::Complete || view.materials.size() < *volume)
        return {Status::IncompleteData};
    const auto last = detail::last_cell(view.region);
    if (!last) return {Status::CoordinateOverflow};
    const auto inside = [&](const Coord& cell) { return detail::contains_cell(view.region, *last, cell); };
    if (!std::ranges::all_of(cells, inside) || !std::ranges::all_of(scars, inside, &CellScar::cell))
        return {Status::OutOfBounds};

    // 仅查询受击格与现存伤痕，不扫描未受击的完整材料数组。
    const auto material_at = [&](const Coord& cell) {
        return view.materials[detail::cell_index(view.region, cell)];
    };
    const auto maximum = [&](MaterialId id) {
        const auto it = std::ranges::lower_bound(rules, id, {}, &MaterialDurability::material);
        return it != rules.end() && it->material == id ? it->maximum : 0u;
    };
    bool stale = false;
    for (const auto& scar : scars) {
        const auto limit = maximum(scar.material);
        if (!limit) return {Status::UnknownMaterial};
        if (scar.current >= limit || material_at(scar.cell) != scar.material) stale = true;
    }
    // 范围选格与结算复核都已按坐标排序，只在调用方给出乱序输入时复制重排。
    std::vector<Coord> ordered;
    if (!std::ranges::is_sorted(cells)) {
        ordered.assign(cells.begin(), cells.end());
        std::ranges::sort(ordered);
        cells = ordered;
    }
    CellTargets result{Status::Success};
    result.targets.reserve(cells.size());
    for (const auto& cell : cells) {
        if (!result.targets.empty() && result.targets.back().cell == cell) continue;
        const auto material = material_at(cell);
        if (!material) continue;
        const auto limit = maximum(material);
        if (!limit) return {Status::UnknownMaterial};
        const auto it = std::ranges::lower_bound(scars, cell, {}, &CellScar::cell);
        const auto current = it != scars.end() && it->cell == cell ? it->current : limit;
        result.targets.push_back({cell, material, current, limit});
    }
    if (stale) return {Status::SnapshotMismatch};
    return result;
}

CellDamagePlan plan_cell_changes(CellDamageView view, std::span<const CellResolution> resolutions) {
    std::vector<CellResolution> ordered(resolutions.begin(), resolutions.end());
    if (!sort_unique(ordered, &CellResolution::cell)) return {Status::InvalidInput};
    std::vector<Coord> cells;
    cells.reserve(ordered.size());
    for (const auto& entry : ordered) {
        if (!entry.material || !entry.before) return {Status::InvalidInput};
        cells.push_back(entry.cell);
    }
    const auto snapshot = collect_cell_targets(view, cells);
    if (snapshot.status != Status::Success) return {snapshot.status};
    if (snapshot.targets.size() != ordered.size()) return {Status::SnapshotMismatch};

    CellDamagePlan result{Status::Success};
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        const auto& [cell, material, before, after] = ordered[i];
        const auto& target = snapshot.targets[i];
        if (material != target.material || before != target.current || after > target.maximum)
            return {Status::SnapshotMismatch};
        if (before == after) continue;
        if (after && after < target.maximum) result.writes.push_back({cell, material, after});
        else if (before < target.maximum) result.removals.push_back(cell);
        if (!after) result.edits.push_back({cell, 0});
    }
    return result;
}

} // namespace gametools::voxel
