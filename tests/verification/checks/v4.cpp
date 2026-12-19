#include <gametools/voxel/cell_damage.hpp>
#include <gametools/voxel/footprint.hpp>
#include <algorithm>
#include <cstdio>

namespace {

using namespace gametools::voxel;
constexpr Region grid{{-2,-1,-1}, {5,3,3}};
constexpr MaterialDurability rules[]{{1,20}, {2,30}};

// 逐格遍历完整小网格，直接累加距离平方。用稠密耐久数组推导稀疏输出。
bool compare(Footprint shape) {
    using S = CellDamageStatus;
    std::array<MaterialId,45> materials{};
    std::vector<CellScar> scars;
    std::vector<Coord> hits;
    CellTargets snapshot{S::Success};
    std::vector<CellResolution> resolved;
    CellDamagePlan expected{S::Success};
    for (int x = -2; x <= 2; ++x)
    for (int y = -1; y <= 1; ++y)
    for (int z = -1; z <= 1; ++z) {
        const Coord cell{x,y,z};
        const unsigned i = (z+1)*15 + (y+1)*5 + (x+2);
        const auto material = materials[i] = i%3;
        const auto maximum = material == 1 ? 20u : 30u;
        const auto current = i%2 ? maximum : maximum/2;
        if (material && current < maximum) scars.push_back({cell,material,current});
        const auto dx = x - shape.center[0], dy = y - shape.center[1], dz = z - shape.center[2];
        if (shape.half_height && (dy < -std::int64_t{*shape.half_height} || dy > *shape.half_height)) continue;
        if (dx*dx + dz*dz + (shape.half_height ? 0 : dy*dy) > shape.radius*shape.radius) continue;
        hits.push_back(cell);
        if (!material) continue;
        snapshot.targets.push_back({cell,material,current,maximum});
        const auto after = i%5 == 0 ? maximum : (i%5 == 1 ? 0 : current-1);
        resolved.push_back({cell,material,current,after});
        if (after != current && after && after < maximum) expected.writes.push_back({cell,material,after});
        if (current < maximum && (!after || after == maximum)) expected.removals.push_back(cell);
        if (!after) expected.edits.push_back({cell,0});
    }
    const auto result = collect_cells(grid, shape, hits.size());
    if (result.status != FootprintStatus::Success || result.cells != hits) return false;
    if (!hits.empty()) {
        const auto rejected = collect_cells(grid, shape, hits.size()-1);
        if (rejected.status != FootprintStatus::LimitExceeded || !rejected.cells.empty()) return false;
        hits.push_back(hits.front());
    }
    std::ranges::reverse(hits);
    std::ranges::reverse(scars);
    std::ranges::reverse(resolved);
    const CellDamageView view{grid, materials, rules, scars, RegionCoverage::Complete};
    return collect_cell_targets(view, hits) == snapshot && plan_cell_changes(view, resolved) == expected;
}

} // namespace

int main() {
    int cases = 0;
    for (int x = -4; x <= 4; ++x)
    for (int y = -3; y <= 3; ++y)
    for (int z = -3; z <= 3; ++z)
    for (unsigned r = 0; r <= 3; ++r)
    for (int h = -1; h <= 2; ++h) {
        Footprint shape{{x,y,z},r};
        if (h >= 0) shape.half_height = static_cast<unsigned>(h);
        if (!compare(shape)) {
            std::fprintf(stderr, "V4/V5: center=(%d,%d,%d) r=%u h=%d\n", x,y,z,r,h);
            return 1;
        }
        ++cases;
    }
    std::printf("V4/V5: %d cases passed\n", cases);
}
