#include <gametools/voxel/cell_damage.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::voxel;
    using S = CellDamageStatus;
    using C = RegionCoverage;
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "cell_damage_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const Region region{{-1, 0, 0}, {2, 1, 2}};
    const Coord wood{-1,0,0}, stone{0,0,0}, air{-1,0,1}, iron{0,0,1};
    const std::vector<MaterialId> materials{1, 2, 0, 3};
    const auto max = std::numeric_limits<std::uint32_t>::max();
    const std::vector<MaterialDurability> rules{{3,max}, {1,20}, {2,30}};
    const std::vector<CellScar> scars{{stone,2,24}, {wood,1,10}};
    const CellDamageView view{region, materials, rules, scars, C::Complete};
    const Coord hits[]{stone, air, wood, wood, iron};
    const auto snapshot = collect_cell_targets(view, hits);
    check(snapshot == CellTargets{S::Success, {{wood,1,10,20}, {stone,2,24,30}, {iron,3,max,max}}}, __LINE__);
    check(collect_cell_targets(view, {}) == CellTargets{S::Success}, __LINE__);

    const CellDamagePlan expected{S::Success, {{stone,2,18}}, {wood}, {{wood,0}}};
    std::vector<CellResolution> changes{{stone,2,24,18}, {wood,1,10,0}, {iron,3,max,max}};
    check(plan_cell_changes(view, changes) == expected, __LINE__);
    std::ranges::reverse(changes);
    check(plan_cell_changes(view, changes) == expected, __LINE__);
    const CellResolution repair[]{{stone,2,24,30}, {wood,1,10,12}};
    check(plan_cell_changes(view, repair) == CellDamagePlan{S::Success, {{wood,1,12}}, {stone}}, __LINE__);
    const CellResolution first[]{{wood,1,20,10}, {stone,2,30,24}, {iron,3,max,0}};
    check(plan_cell_changes({region, materials, rules, {}, C::Complete}, first) ==
          CellDamagePlan{S::Success, {{wood,1,10}, {stone,2,24}}, {}, {{iron,0}}}, __LINE__);
    check(plan_cell_changes(view, {}) == CellDamagePlan{S::Success}, __LINE__);

    // 前面已有可提交的清除和写入，末条失败仍须整批拒绝。
    const auto reject = [&](CellDamageView input, S error, int line) {
        const auto old_materials = materials;
        const auto old_scars = scars;
        const auto old_rules = rules;
        const auto old_changes = changes;
        check(plan_cell_changes(input, changes) == CellDamagePlan{error} && changes == old_changes &&
              materials == old_materials && scars == old_scars && rules == old_rules, line);
    };
    auto bad = view;
    bad.coverage = C::Incomplete;
    reject(bad, S::IncompleteData, __LINE__);
    bad = view;
    bad.materials = view.materials.first(2);
    reject(bad, S::IncompleteData, __LINE__);
    bad = view;
    bad.region.origin[0] = std::numeric_limits<std::int64_t>::max();
    reject(bad, S::CoordinateOverflow, __LINE__);
    bad = view;
    bad.rules = view.rules.subspan(1);
    reject(bad, S::UnknownMaterial, __LINE__);
    const MaterialDurability duplicates[]{{1,20}, {1,20}};
    bad.rules = duplicates;
    reject(bad, S::InvalidInput, __LINE__);
    bad = view;
    const CellScar stale[]{{stone,1,13}};
    bad.scars = stale;
    reject(bad, S::SnapshotMismatch, __LINE__);
    const CellScar full[]{{wood,1,20}};
    bad.scars = full;
    reject(bad, S::SnapshotMismatch, __LINE__);
    const CellScar doubled[]{{wood,1,12}, {wood,1,13}};
    bad.scars = doubled;
    reject(bad, S::InvalidInput, __LINE__);
    changes.push_back({wood,1,10,0});
    reject(view, S::InvalidInput, __LINE__);
    changes.back() = {{-2,0,0},1,10,0};
    reject(view, S::OutOfBounds, __LINE__);
    changes.back() = {air,1,10,0};
    reject(view, S::SnapshotMismatch, __LINE__);
    changes.pop_back();
    changes.front() = {iron,3,max-1,1};
    reject(view, S::SnapshotMismatch, __LINE__);
    changes.front() = {iron,2,max,1};
    reject(view, S::SnapshotMismatch, __LINE__);
    changes.front() = {stone,2,24,31};
    changes.pop_back();
    reject(view, S::SnapshotMismatch, __LINE__);
    return failures ? 1 : 0;
}
