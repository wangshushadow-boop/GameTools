#include <gametools/building/batch.hpp>
#include <gametools/destruction/collapse.hpp>
#include <gametools/destruction/damage.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace gametools::building;
using namespace gametools::destruction;
using Space = EndpointSpace;
using Load = std::uint64_t;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

struct Tower {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;
    std::vector<NodeLoad> loads;
    std::vector<EdgeCapacity> capacities;

    // 蓝图完全独立，实例与连接均沿用蓝图内编号。两根柱脚直接锚定。
    explicit Tower(const BatchPlan& plan, Load left, Load right) {
        for (const auto& p : plan.parts) {
            nodes.push_back({p.local_id, p.local_id == 40});
            if (p.anchored) anchors.push_back({p.local_id, 2});
            loads.push_back({p.local_id, p.local_id == 30 ? 11u : 0u, 100});
        }
        for (const auto& j : plan.joints) {
            edges.push_back({j.id, j.a.key.instance, j.b.key.instance, 1, 1});
            capacities.push_back({j.id, j.id == 1 ? left : j.id == 2 ? right : 100});
        }
    }

    bool can_place() const {
        const auto s = analyze_stability(nodes, anchors, edges);
        if (s.status != StabilityStatus::Success || !s.detached_groups.empty()) return false;
        const auto load = analyze_load(s, loads, capacities);
        return load.status == LoadStatus::Success && load.overloaded_nodes.empty() && load.overloaded_edges.empty();
    }

    CollapsePlan fire(std::size_t rounds) const {
        const TargetKey key{TargetKind::Joint, 1};
        const Durability targets[]{{key, 100, 100}};
        const Hit hits[]{{key, 42, 2}, {key, 62, 2}};
        const auto damage = plan_damage(targets, hits);
        check(damage == DamagePlan{DamageStatus::Success, {{key, 100, 0}}}, "两发应打断左接头");
        const ConnectionId cut[]{damage.changes.front().key.id};
        return plan_collapse(nodes, anchors, edges, loads, capacities, {}, cut, rounds);
    }
};

BatchJoint joint(ConnectionId id, NodeId a, NodeId b) {
    return {id, {Space::Local, {a, id}}, {Space::Local, {b, id}}};
}
}

int main() {
    BatchPart parts[]{
        {40, {4}, {{{40, 3}, {1, 2, 0}, 1, -2, SocketUse::Attachment}}},
        {30, {3}, {{{30, 1}, {0, 1, 0}, 1, -2}, {{30, 2}, {2, 1, 0}, 1, -2}, {{30, 3}, {1, 2, 0}, 1, 2}}},
        {20, {2}, {{{20, 2}, {2, 1, 0}, 1, 2}}, true},
        {10, {1}, {{{10, 1}, {0, 1, 0}, 1, 2}}, true}
    };
    BatchJoint joints[]{joint(3, 30, 40), joint(2, 20, 30), joint(1, 10, 30)};
    const auto plan = plan_batch(parts, joints, {}, {});
    check(plan.status == BatchStatus::Success, "批内配对失败");
    std::ranges::reverse(parts);
    std::ranges::reverse(joints);
    check(plan == plan_batch(parts, joints, {}, {}), "蓝图计划依赖输入顺序");
    const SlotId blocked[]{4};
    check(plan_batch(parts, joints, {}, blocked) == BatchPlan{BatchStatus::Occupied}, "末件冲突须整批拒绝");
    std::size_t stock = 4;
    std::vector<SlotId> occupied;
    // 样例每件消耗一份材料。提交时复核当前槽位，全部通过才扣料和发布。
    const auto build = [&](Load left) {
        const auto fresh = plan_batch(parts, joints, {}, occupied);
        if (fresh != plan || stock < fresh.parts.size() || !Tower(fresh, left, 8).can_place()) return false;
        auto staged = occupied;
        for (const auto& part : fresh.parts)
            staged.insert(staged.end(), part.slots.begin(), part.slots.end());
        stock -= fresh.parts.size();
        occupied.swap(staged);
        return true;
    };
    check(!build(5) && stock == 4 && occupied.empty(), "左接头需承担 6 N");
    stock = 3;
    check(!build(8) && stock == 3 && occupied.empty(), "缺一份料不得提交");
    stock = 4;
    check(build(8) && !stock && occupied == std::vector<SlotId>{1, 2, 3, 4},
          "双柱承重通过后一次扣料并提交全部占位");
    Tower tower(plan, 8, 8);
    const auto state = analyze_stability(tower.nodes, tower.anchors, tower.edges);
    const auto load = analyze_load(state, tower.loads, tower.capacities);
    check(load.edges == std::vector<LoadValue>{{1, 6}, {2, 5}, {3, 0}}, "分载余数分配错误");
    check(tower.fire(1) == CollapsePlan{CollapseStatus::Incomplete}, "超预算不得发布部分结果");
    const auto fall = tower.fire(2);
    check(fall.status == CollapseStatus::Success && fall.rounds.size() == 2 &&
          fall.broken == std::vector<ConnectionId>{1} &&
          fall.rounds[0].overloaded_edges == std::vector<ConnectionId>{2} &&
          fall.rounds[1].detached_groups == std::vector<std::vector<NodeId>>{{30, 40}} &&
          fall.remaining == std::vector<NodeId>{10, 20}, "平台和挂件应一起脱落");
    std::ranges::reverse(tower.nodes);
    std::ranges::reverse(tower.edges);
    check(tower.fire(8) == fall && tower.can_place(), "重算改变原图或输入顺序影响结果");
    const auto held = Tower(plan, 8, 11).fire(1);
    check(held.status == CollapseStatus::Success && held.rounds.empty() &&
          held.remaining == std::vector<NodeId>{10, 20, 30, 40}, "右接头 11 N 应足够");

    // 另一条分支只损伤左接头。耐久尚未归零，承载下降也可能触发连锁失效。
    const TargetKey left{TargetKind::Joint, 1};
    const Durability initial[]{{left, 100, 100}};
    const Hit scratch[]{{left, 40, 0}};
    const auto injury = plan_damage(initial, scratch);
    check(injury == DamagePlan{DamageStatus::Success, {{left, 100, 60}}}, "左接头剩余耐久");
    auto weakened = tower.capacities;
    weakened[0].capacity = 8ull * injury.changes[0].after / initial[0].maximum;
    const auto cascade = plan_collapse(tower.nodes, tower.anchors, tower.edges, tower.loads, weakened, {}, {}, 3);
    check(cascade.status == CollapseStatus::Success && cascade.broken.empty() && cascade.rounds.size() == 3 &&
          cascade.rounds[0].overloaded_edges == std::vector<ConnectionId>{1} &&
          cascade.rounds[1].overloaded_edges == std::vector<ConnectionId>{2} &&
          cascade.rounds[2].detached_groups == fall.rounds[1].detached_groups, "损伤降载后三轮坍塌");

    // 整批只有互相连接的构件，没有地基时不得施工。
    for (auto& part : parts) part.anchored = false;
    const auto loose = plan_batch(parts, joints, {}, {});
    check(loose.status == BatchStatus::Success && !Tower(loose, 8, 8).can_place(), "不得用内部连接代替支点");
}
