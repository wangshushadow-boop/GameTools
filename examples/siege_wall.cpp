#include <gametools/building/replacement.hpp>
#include <gametools/destruction/damage.hpp>
#include <gametools/destruction/support.hpp>
#include <gametools/voxel/cell_damage.hpp>
#include <gametools/voxel/footprint.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>

namespace {

using namespace gametools::voxel;
using namespace gametools::destruction;
using Groups = std::vector<std::vector<NodeId>>;
constexpr Region wall_region{{-2,0,0}, {5,3,1}};
constexpr Footprint column{{0,1,0}, 0, 1};
constexpr MaterialDurability rules[]{{1,20}, {2,30}};
constexpr NodeId hanger = 0;
constexpr Coord cell(std::size_t i) {
    return {static_cast<int>(i%5)-2, static_cast<int>(i/5), 0};
}

void check(bool ok, const char* step) {
    if (ok) return;
    std::fprintf(stderr, "siege_wall: %s\n", step);
    std::exit(EXIT_FAILURE);
}

// 同次炮击可能由多个碰撞盒报告同一格。不同炮击各自扣减防护。
CellDamagePlan shoot(CellDamageView view, Footprint shape, unsigned shots = 1) {
    const auto scope = collect_cells(view.region, shape, 15);
    check(scope.status == FootprintStatus::Success, "测试范围合法");
    auto contacts = scope.cells;
    if (!contacts.empty()) contacts.push_back(contacts.front());
    const auto snapshot = collect_cell_targets(view, contacts);
    if (snapshot.status != CellDamageStatus::Success) return {snapshot.status};
    std::vector<Durability> targets;
    std::vector<Hit> hits;
    for (const auto& target : snapshot.targets) {
        const TargetKey key{TargetKind::Cell, targets.size()};
        targets.push_back({key, target.current, target.maximum});
        for (unsigned i = 0; i < shots; ++i)
            hits.push_back({key, 12, target.material == 1 ? 2u : 6u});
    }
    const auto damage = plan_damage(targets, hits);
    check(damage.status == DamageStatus::Success, "逐击计算");
    std::vector<CellResolution> changes;
    for (const auto& change : damage.changes) {
        const auto& target = snapshot.targets.at(change.key.id);
        changes.push_back({target.cell, target.material, change.before, change.after});
    }
    return plan_cell_changes(view, changes);
}

struct Wall {
    std::uint64_t instance = 10, version = 0;
    ConnectionId joint = 50;
    NodeId last_node = 100;
    std::array<MaterialId,15> materials;
    std::array<std::optional<NodeId>,15> owners;
    std::vector<CellScar> scars;
    std::vector<std::size_t> feet{0};
    bool attached = true;

    Wall() {
        materials.fill(1);
        owners.fill(last_node);
    }
    bool operator==(const Wall&) const = default;

    SupportResult support() const {
        std::set<NodeId> nodes;
        for (auto part : owners)
            if (part) nodes.insert(*part);
        std::vector<NodeId> anchors;
        for (auto i : feet) anchors.push_back(owners[i].value());
        std::vector<Connection> edges;
        if (attached) {
            nodes.insert(hanger);
            if (owners[9]) edges.push_back({joint, *owners[9], hanger});
        }
        const std::vector<NodeId> ids(nodes.begin(), nodes.end());
        return analyze_support(ids, anchors, edges);
    }
};

// 完整墙原位更换加固模板，保留右侧挂件。节点号与构件、接头 ID 分开分配。
void upgrade(Wall& wall) {
    using namespace gametools::building;
    const SlotId slots[]{5};
    const Socket local[]{{{wall.instance,1},cell(9),1,3,SocketUse::Attachment,1,1}};
    const Socket other[]{{{70,1},cell(9),1,-3,SocketUse::Attachment,1,1}};
    const IncidentJoint old[]{{wall.joint,local[0].key,other[0].key}};
    const PartSnapshot current{{wall.instance,slots,local},other,old};
    const auto original = wall;
    const auto missing = plan_replacement(current, {11,slots,{}}, {}, slots);
    check(missing == PartChange{ChangeStatus::RequiredJoint} && wall == original, "缺少必保接头拒绝换墙");
    const Socket fresh[]{{{11,2},cell(9),1,3,SocketUse::Attachment}};
    const JointRemap mapping[]{{wall.joint,51,fresh[0].key}};
    const auto change = plan_replacement(current, {11,slots,fresh}, mapping, slots);
    check(change.status == ChangeStatus::Success && change.released.empty() && change.added.empty() &&
          change.removed_joints == std::vector<ConnectionId>{50} &&
          change.added_joints == std::vector<IncidentJoint>{{51,{11,2},{70,1}}}, "换墙重绑挂件");
    wall.instance = change.added_joints.front().local.instance;
    wall.joint = change.added_joints.front().id;
    wall.owners.fill(++wall.last_node);
    ++wall.version;
}

struct Outcome {
    Groups groups;
    ChunkUpdates chunks;
};

// 整个示例只提交一面墙的同版本计划。残件与刷新范围准备完毕才替换原快照。
std::optional<Outcome> commit(Wall& wall, std::uint64_t version, const CellDamagePlan& plan,
                              bool debris_ready = true) {
    if (plan.status != CellDamageStatus::Success || version != wall.version) return std::nullopt;
    Wall next = wall;
    const auto batch = apply_edits(wall_region, next.materials, plan.edits, 16);
    if (batch.status != EditStatus::Success) return std::nullopt;
    std::erase_if(next.scars, [&](const CellScar& scar) {
        return std::ranges::find(plan.removals, scar.cell) != plan.removals.end() ||
               std::ranges::find(plan.writes, scar.cell, &CellScar::cell) != plan.writes.end() ||
               std::ranges::find(batch.changes, scar.cell, &CellChange::cell) != batch.changes.end();
    });
    next.scars.insert(next.scars.end(), plan.writes.begin(), plan.writes.end());
    if (!batch.changes.empty()) {
        const auto pieces = label_components(wall_region, next.materials, RegionCoverage::Complete);
        if (pieces.status != ComponentStatus::Success ||
            pieces.sizes.size() > std::numeric_limits<NodeId>::max() - next.last_node) return std::nullopt;
        for (std::size_t i = 0; i < next.owners.size(); ++i) {
            if (pieces.labels[i]) next.owners[i] = next.last_node + pieces.labels[i];
            else next.owners[i].reset();
        }
        next.last_node += pieces.sizes.size();
        std::erase_if(next.feet, [&](auto i) { return !next.owners[i]; });
    }
    const auto support = next.support();
    if (support.status != SupportStatus::Success || (!debris_ready && !support.detached_groups.empty()))
        return std::nullopt;
    for (const auto& group : support.detached_groups) {
        if (std::ranges::binary_search(group, hanger)) next.attached = false;
        for (std::size_t i = 0; i < next.owners.size(); ++i) {
            if (next.owners[i] && std::ranges::binary_search(group, *next.owners[i])) {
                next.owners[i].reset();
                next.materials[i] = 0;
                std::erase_if(next.scars, [&](const CellScar& scar) { return scar.cell == cell(i); });
            }
        }
    }
    std::vector<Coord> changed;
    for (std::size_t i = 0; i < next.materials.size(); ++i)
        if (wall.materials[i] != next.materials[i]) changed.push_back(cell(i));
    const auto chunks = affected_chunks(changed, 16);
    const auto settled = next.support();
    if (!chunks || settled.status != SupportStatus::Success || !settled.detached_groups.empty())
        return std::nullopt;
    if (next != wall) ++next.version;
    wall = next;
    return Outcome{support.detached_groups, *chunks};
}

CellDamageView view(const Wall& wall, RegionCoverage coverage = RegionCoverage::Complete) {
    return {wall_region, wall.materials, rules, wall.scars, coverage};
}

void breach(bool two_feet) {
    Wall wall;
    if (two_feet) wall.feet.push_back(4);
    upgrade(wall);
    const auto before = wall;
    const auto first = shoot(view(wall), column);
    const auto bruise = commit(wall, wall.version, first);
    check(bruise && bruise->groups.empty() && bruise->chunks.changed.empty() &&
          wall.owners == before.owners && wall.last_node == before.last_node &&
          wall.scars == std::vector<CellScar>{{cell(2),1,10}, {cell(7),1,10}, {cell(12),1,10}}, "首击只写伤痕");
    const auto wounded = wall;
    const auto second = shoot(view(wall), column);
    const auto missing = shoot(view(wall, RegionCoverage::Incomplete), column);
    check(!commit(wall, wall.version, missing) && wall == wounded, "缺块不改伤痕");
    check(!commit(wall, before.version, first) && wall == wounded, "过期快照拒绝");
    Wall exhausted = wall;
    exhausted.last_node = std::numeric_limits<NodeId>::max()-1;
    const auto saved = exhausted;
    check(!commit(exhausted, exhausted.version, second) && exhausted == saved, "需要两个新片段，编号仅剩一个");
    if (!two_feet)
        check(!commit(wall, wall.version, second, false) && wall == wounded, "残件准备失败回滚");
    const auto cut = commit(wall, wall.version, second);
    const Groups expected = two_feet ? Groups{} : Groups{{hanger,103}};
    check(cut && cut->groups == expected && wall.attached == two_feet && wall.scars.empty(), "击穿与移交");
    for (std::size_t i = 0; i < 15; ++i) {
        std::optional<NodeId> owner;
        if (i%5 < 2) owner = 102;
        if (two_feet && i%5 > 2) owner = 103;
        check(wall.owners[i] == owner && wall.materials[i] == (owner ? 1u : 0u), "断墙各格归属");
    }
    const CellDamagePlan patch{CellDamageStatus::Success, {}, {}, {{cell(2),1}, {cell(7),1}, {cell(12),1}}};
    const auto repaired = commit(wall, wall.version, patch);
    check(repaired && repaired->groups.empty() && wall.last_node == 104 && wall.attached == two_feet &&
          std::ranges::count(wall.owners, std::optional<NodeId>{104}) == (two_feet ? 15 : 9), "修补合并且不召回残件");
    const auto fixed = wall;
    check(commit(wall, wall.version, patch) && wall == fixed, "重复修补不换号");
}

} // namespace

int main() {
    const MaterialId bricks[]{1,2,0};
    const CellDamageView mixed{{{}, {3,1,1}}, bricks, rules, {}, RegionCoverage::Complete};
    check(shoot(mixed, {{1,0,0},1}, 2) ==
          CellDamagePlan{CellDamageStatus::Success, {{{1,0,0},2,18}}, {}, {{{},0}}}, "两击木格清空、石格余 18");
    breach(false);
    breach(true);
    Wall wall;
    const auto bruise = shoot(view(wall), {cell(9),0});
    check(commit(wall, wall.version, bruise) && wall.scars.size() == 1, "挂件接触格受损");
    const auto wounded = wall;
    CellDamagePlan replace{CellDamageStatus::Success, {}, {}, {{cell(9),1}}};
    check(commit(wall, wall.version, replace) && wall == wounded, "同材质重复写入不修复");
    auto changed = wall;
    replace.edits.front().material = 2;
    check(commit(changed, changed.version, replace) && changed.scars.empty() && changed.attached, "换料清除旧伤痕");
    const auto anchor = shoot(view(wall), {cell(0),0}, 2);
    const auto fall = commit(wall, wall.version, anchor);
    check(anchor.edits == std::vector<CellEdit>{{cell(0),0}} && fall && fall->groups == Groups{{hanger,101}} &&
          std::ranges::count(wall.materials, 0u) == 15 && !wall.attached && wall.scars.empty() &&
          fall->chunks.changed.size() == 2 && fall->chunks.refresh.size() == 6, "移交其余 14 格及挂件后重新计算刷新范围");
}
