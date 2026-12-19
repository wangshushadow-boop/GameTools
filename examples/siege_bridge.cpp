#include <gametools/building/placement.hpp>
#include <gametools/building/snap.hpp>
#include <gametools/destruction/damage.hpp>
#include <gametools/destruction/stability.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace {
using namespace gametools::building;
using namespace gametools::destruction;
using Groups = std::vector<std::vector<NodeId>>;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

struct Bridge {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;
    std::vector<Durability> health;
    std::map<SlotId, NodeId> slots;
    Groups debris;
    std::map<std::uint64_t, Hit> receipts;
    bool operator==(const Bridge&) const = default;

    // 试验场只用一格构件。每个配对使用独立类型，保证没有互斥的备选边。
    void place(NodeId id, SlotId slot, std::int64_t x, std::int64_t y,
               std::initializer_list<std::pair<ConnectionId, NodeId>> supports, bool lamp = false) {
        const bool base = supports.size() == 0;
        const LocalPoint point{double(x), double(y), 0};
        std::vector<Socket> local, nearby;
        for (const auto& [edge, node] : supports) {
            const auto type = static_cast<std::uint32_t>(edge);
            local.push_back({{id, edge}, {}, type, -2, lamp ? SocketUse::Attachment : SocketUse::Structural});
            nearby.push_back({{node, edge}, {x, y, 0}, type, 2});
        }
        std::vector<Contact> contacts;
        if (!base) {
            const OrientedTemplate shape[]{{1, 0, local}};
            const auto poses = generate_poses(shape, nearby);
            check(poses.status == SocketStatus::Success && poses.poses.size() == 1 &&
                  poses.poses[0].origin == GridPoint{x, y, 0}, "接头定位失败");
            const auto graph = analyze_stability(nodes, anchors, edges);
            check(graph.status == StabilityStatus::Success, "施工前的支撑图非法");
            for (const auto& pair : poses.poses[0].pairs) {
                const auto state = std::ranges::find(graph.states, pair.b.instance, &StabilityState::node);
                contacts.push_back({pair.a.number, pair.b.instance, 1, 1,
                                    state != graph.states.end() && state->reachable});
            }
        }
        std::vector<SlotId> occupied;
        for (const auto& [key, owner] : slots) occupied.push_back(key);
        const SlotId required[]{slot};
        const Candidate pose[]{{1, point, 0, required, contacts, base}};
        const auto plan = plan_placement({point, 0, 0, 1, base}, pose, occupied);
        check(plan.status == PlacementStatus::Success && plan.joints.size() == supports.size(), "试放失败");
        slots.emplace(plan.slots[0], id);
        nodes.push_back({id, lamp});
        if (plan.anchored) anchors.push_back({id, 3});
        for (const auto& joint : plan.joints) {
            edges.push_back({joint.id, joint.node, id, lamp ? 0u : 1u, 1});
            health.push_back({{TargetKind::Joint, joint.id}, 100, 100});
        }
    }

    void deck(std::uint64_t generation) {
        const auto first = 100 * generation;
        place(30 + generation, 3, 0, 2, {{first + 2, 20}});
        place(40 + generation, 4, 1, 2, {{first + 3, 30 + generation}, {first + 4, 50}});
        place(70 + generation, 7, 0, 3, {{first + 6, 30 + generation}}, true);
    }

    bool strike(std::uint64_t operation, Hit hit, bool can_spawn = true) {
        if (const auto old = receipts.find(operation); old != receipts.end()) return old->second == hit;
        const auto damage = plan_damage(health, std::span(&hit, 1));
        if (damage.status != DamageStatus::Success || damage.changes.size() != 1) return false;
        Bridge staged = *this;
        const auto& change = damage.changes.front();
        std::ranges::find(staged.health, change.key, &Durability::key)->current = change.after;
        if (!change.after) {
            std::erase_if(staged.edges, [&](const auto& e) { return e.id == change.key.id; });
            const auto graph = analyze_stability(nodes, anchors, staged.edges);
            if (graph.status != StabilityStatus::Success || (!can_spawn && !graph.detached_groups.empty()))
                return false;
            std::erase_if(staged.edges, [&](const auto& e) {
                return std::ranges::binary_search(graph.separated, e.id);
            });
            for (const auto& group : graph.detached_groups) {
                const auto leaves = [&](NodeId id) { return std::ranges::binary_search(group, id); };
                std::erase_if(staged.nodes, [&](const auto& n) { return leaves(n.id); });
                std::erase_if(staged.slots, [&](const auto& p) { return leaves(p.second); });
                std::erase_if(staged.edges, [&](const auto& e) { return leaves(e.a) || leaves(e.b); });
                staged.debris.push_back(group);
            }
            std::erase_if(staged.health, [&](const auto& t) {
                return std::ranges::find(staged.edges, t.key.id, &StabilityEdge::id) == staged.edges.end();
            });
        }
        staged.receipts.emplace(operation, hit);
        *this = std::move(staged);
        return true;
    }
};
}

int main() {
    Bridge b;
    b.place(10, 1, 0, 0, {});
    b.place(60, 6, 1, 0, {});
    b.place(20, 2, 0, 1, {{1, 10}});
    b.place(50, 5, 1, 1, {{5, 60}});
    const auto pillars = b;
    b.deck(0);
    const TargetKey left{TargetKind::Joint, 2};
    const Hit second{left, 60, 0}, last{{TargetKind::Joint, 4}, 100, 0};
    check(b.strike(1, {left, 40, 0}) && b.debris.empty(), "首次损伤");
    const Repair repair[]{{left, 40}};
    check(plan_repair(b.health, repair) == DamagePlan{DamageStatus::Success, {{left, 60, 100}}}, "维修分支");
    check(b.strike(2, second), "左接头归零");
    const auto wounded = b;
    check(b.strike(2, second) && !b.strike(2, last) && b == wounded, "重发和同号改参");
    check(plan_repair(b.health, repair).status == DamageStatus::MissingTarget, "断边必须重建");
    const auto graph = analyze_stability(b.nodes, b.anchors, b.edges);
    check(graph.status == StabilityStatus::Success && graph.detached_groups.empty() &&
          graph.states[2] == StabilityState{30, true, 0, 3} &&
          graph.states.back() == StabilityState{70, true, 0, 4}, "剩余零预算仍能挂灯");
    check(!b.strike(3, last, false) && b == wounded, "残件准备失败必须回滚");
    check(b.strike(3, last) && b.debris == Groups{{30, 40, 70}}, "桥面和灯只移交一次");
    check(b.nodes == pillars.nodes && b.edges == pillars.edges && b.health == pillars.health &&
          b.slots == pillars.slots && b.anchors == pillars.anchors, "清场保留全部地基与柱");
    b.debris.clear();
    b.deck(1);
    const auto rebuilt = b;
    check(b.strike(3, last) && !b.strike(4, last) && b == rebuilt, "重建后旧命中不得作用于新接头");
    const auto final = analyze_stability(b.nodes, b.anchors, b.edges);
    check(final.status == StabilityStatus::Success && final.detached_groups.empty(), "新桥面应稳定");
}
