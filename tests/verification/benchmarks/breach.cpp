#include "benchmark.hpp"
#include <gametools/voxel/cell_damage.hpp>
#include <gametools/voxel/footprint.hpp>
#include <cstdio>
#include <utility>

namespace {

using namespace gametools::voxel;

template<class Run, class Expected, class Reset = void (*)()>
bool measure(const char* name, Run run, const Expected& expected, Reset reset = [] {}) {
    benchmark::Measurement m{};
    const auto check = [&](const auto& result) { return result == expected; };
    if (const int error = benchmark::measure(m, run, check, reset)) {
        std::fprintf(stderr, "%s: mismatch (phase %d)\n", name, error);
        return false;
    }
    std::printf("workload=%s median_us=%.3f p95_us=%.3f new_per_sample=%zu temporary_per_sample=%zu\n",
                name, m.median_us, m.p95_us, m.allocations, m.temporary);
    return true;
}

} // namespace

int main() {
    constexpr Region region{{}, {20,32,20}};
    constexpr std::size_t volume = 20*32*20;
    constexpr Footprint sphere{{8,8,8}, 4};
    constexpr MaterialDurability rules[]{{1,20}};
    constexpr auto complete = RegionCoverage::Complete;
    const std::vector<MaterialId> full(volume, 1);
    FootprintResult scope{FootprintStatus::Success, {}, 9*9*9};
    std::vector<CellScar> scars;
    CellTargets targets{CellDamageStatus::Success};
    std::vector<CellResolution> resolutions;
    CellDamagePlan damage{CellDamageStatus::Success};
    EditResult opening{EditStatus::Success, {}, {{{0,0,0}}, {{0,0,0}}}};
    ComponentResult solid{ComponentStatus::Success, std::vector<std::size_t>(volume,1), {volume}};
    auto wall = full;
    auto breached = solid;
    // 在完整区域中取厚五格的墙。球形缺口贯穿墙体，但外围仍是一片。
    for (int x = 0; x < 20; ++x)
    for (int y = 0; y < 32; ++y)
    for (int z = 0; z < 20; ++z) {
        const int i = (z*32+y)*20+x;
        const Coord cell{x,y,z};
        const int dx = x-8, dy = y-8, dz = z-8;
        const bool inside = dx*dx + dy*dy + dz*dz <= 16;
        if (inside) scope.cells.push_back(cell);
        if (z < 6 || z > 10) wall[i] = 0;
        if (!wall[i] || inside) {
            breached.labels[i] = 0;
            --breached.sizes[0];
        }
        if (!wall[i] || !inside) continue;
        const bool wounded = (x+y+z)%2 == 0;
        if (wounded) scars.push_back({cell,1,10});
        const auto before = wounded ? 10u : 20u;
        targets.targets.push_back({cell,1,before,20});
        resolutions.push_back({cell,1,before,before-10});
        if (wounded) {
            damage.removals.push_back(cell);
            damage.edits.push_back({cell,0});
        } else {
            damage.writes.push_back({cell,1,10});
        }
        opening.changes.push_back({cell,1,0});
    }
    const CellDamageView view{region,wall,rules,scars,complete};
    std::printf("region=20x32x20 warmup=%d samples=%d selected=%zu solid_hits=%zu scars=%zu\n",
                benchmark::warmup, benchmark::samples, scope.cells.size(), targets.targets.size(), scars.size());
    if (!measure("V4.sphere", [&] { return collect_cells(region,sphere,volume); }, scope) ||
        !measure("V5.targets", [&] { return collect_cell_targets(view,scope.cells); }, targets) ||
        !measure("V5.changes", [&] { return plan_cell_changes(view,resolutions); }, damage) ||
        !measure("V3.solid", [&] { return label_components(region,full,complete); }, solid)) return 1;

    // 独立测量整批清除的成本，所有命中实心格均击穿。
    std::vector<CellEdit> edits;
    auto expected_materials = wall;
    for (const auto& change : opening.changes) edits.push_back({change.cell,0});
    for (std::size_t i = 0; i < volume; ++i)
        if (!breached.labels[i]) expected_materials[i] = 0;
    std::vector<MaterialId> materials;
    const auto run = [&] {
        auto batch = apply_edits(region, materials, edits, 16);
        auto pieces = label_components(region, materials, complete);
        return std::pair{std::move(batch), std::move(pieces)};
    };
    const auto check = [&](const auto& result) {
        return result.first == opening && result.second == breached && materials == expected_materials;
    };
    benchmark::Measurement m{};
    if (int error = benchmark::measure(m, run, check, [&] { materials = wall; })) return error;
    std::printf("workload=V2+V3.breach median_us=%.3f p95_us=%.3f new_per_sample=%zu temporary_per_sample=%zu\n",
                m.median_us, m.p95_us, m.allocations, m.temporary);
}
