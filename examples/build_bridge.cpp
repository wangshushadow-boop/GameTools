#include <gametools/building/placement.hpp>
#include <gametools/destruction/support.hpp>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <vector>

namespace {

using namespace gametools::building;
using namespace gametools::destruction;
using Groups = std::vector<std::vector<NodeId>>;

void check(bool ok, const char* step) {
    if (!ok) {
        std::fprintf(stderr, "build_bridge: %s\n", step);
        std::exit(EXIT_FAILURE);
    }
}

// 原址重建时沿用姿态和槽位，节点与接头由调用方另分配 ID。
struct Site {
    std::uint64_t id;
    LocalPoint position;
    std::vector<SlotId> slots;
    bool ground = false;
};

struct Bridge {
    std::map<NodeId, std::vector<SlotId>> slots_by_node;
    std::vector<NodeId> anchors;
    std::vector<Connection> connections;
    std::vector<ConnectionId> broken;

    bool operator==(const Bridge&) const = default;

    PlacementStatus place(NodeId node, const Site& site, std::initializer_list<Joint> nearby = {}) {
        std::vector<SlotId> occupied;
        for (const auto& [id, slots] : slots_by_node)
            occupied.insert(occupied.end(), slots.begin(), slots.end());

        // 只在静态图已稳定时搭建。桥上接头同型，已脱落的对端不能提供支撑。
        std::vector<Contact> contacts;
        for (const auto& joint : nearby)
            contacts.push_back({joint.id, joint.node, 1, 1, slots_by_node.contains(joint.node)});
        const PlacementRequest request{site.position, 0, 0, 1, site.ground};
        const Candidate candidates[]{{site.id, site.position, 0, site.slots, contacts, site.ground}};
        const auto plan = plan_placement(request, candidates, occupied);
        if (plan.status != PlacementStatus::Success) return plan.status;

        check(slots_by_node.emplace(node, plan.slots).second, "重复使用在场节点 ID");
        if (plan.anchored) anchors.push_back(node);
        for (const auto& joint : plan.joints)
            connections.push_back({joint.id, node, joint.node});
        return plan.status;
    }

    // 主动拆除和移交残件都需要释放槽位、接头及关联的断边记录。
    bool remove(NodeId node) {
        if (!slots_by_node.erase(node)) return false;
        std::erase(anchors, node);
        std::erase_if(connections, [&](const Connection& edge) {
            if (edge.a != node && edge.b != node) return false;
            std::erase(broken, edge.id);
            return true;
        });
        return true;
    }

    Groups settle() {
        std::vector<NodeId> nodes;
        for (const auto& [id, slots] : slots_by_node) nodes.push_back(id);
        auto [status, groups] = analyze_support(nodes, anchors, connections, broken);
        check(status == SupportStatus::Success, "静态图或断边引用无效");
        for (const auto& group : groups)
            for (const auto node : group) check(remove(node), "重复移交残件");
        return groups;
    }
};

} // namespace

int main() {
    using Status = gametools::building::PlacementStatus;
    const Site left{103, {0, 2, 0}, {301, 302}};
    const Site right{104, {1, 2, 0}, {401, 402}};
    Bridge bridge;
    check(bridge.place(10, {101, {0, 0, 0}, {100}, true}) == Status::Success, "左地基");
    check(bridge.place(60, {106, {1, 0, 0}, {600}, true}) == Status::Success, "右地基");
    const auto foundations = bridge;
    check(bridge.place(20, {102, {0, 1, 0}, {200}}, {{'a', 10}}) == Status::Success, "左柱");
    check(bridge.place(50, {105, {1, 1, 0}, {500}}, {{'e', 60}}) == Status::Success, "右柱");
    check(bridge.settle().empty(), "两根柱应各自有支撑");
    const auto pillars = bridge;

    check(bridge.place(30, left, {{'b', 20}}) == Status::Success, "左桥面");
    const auto before = bridge;
    check(bridge.place(99, {199, {0, 2, 0}, {302, 999}}, {{'x', 20}}) == Status::Occupied,
          "部分占位冲突应拒绝");
    check(bridge == before, "拒绝后不应新增节点、槽位或接头");
    check(bridge.place(40, right, {{'c', 30}, {'d', 50}}) == Status::Success, "右桥面与中缝");
    check(bridge.connections.size() == 5 && bridge.settle().empty(), "完整桥面");

    // 断左、修左、断右，最后两端同时断开。中缝仍在，桥面作为一组移交。
    bridge.broken.push_back('b');
    check(bridge.settle().empty(), "右侧仍支撑桥面");
    check(std::erase(bridge.broken, 'b') == 1 && bridge.settle().empty(), "修复左接头");
    bridge.broken.push_back('d');
    check(bridge.settle().empty(), "修复后的左侧仍支撑桥面");
    bridge.broken.push_back('b');
    check(bridge.settle() == Groups{{30, 40}}, "两片桥面应一起脱落");
    check(bridge == pillars && bridge.settle().empty(), "清场后仅剩地基和柱，不重复脱落");
    check(bridge.place(99, right, {{'x', 30}}) == Status::Unsupported && bridge == pillars,
          "已脱落的桥面不能继续提供支撑");

    check(bridge.place(31, left, {{'B', 20}}) == Status::Success, "原位重建左桥面");
    check(bridge.place(41, right, {{'C', 31}, {'D', 50}}) == Status::Success, "原位重建右桥面");
    const auto rebuilt = bridge;
    check(!bridge.remove(30) && !bridge.remove(40) && bridge == rebuilt, "旧 ID 不得拆除新桥面");
    check(bridge.connections.size() == 5 && bridge.settle().empty(), "重建后恢复两端支撑");
    check(bridge.remove(20) && bridge.settle().empty(), "拆左柱后仍稳定");
    check(bridge.remove(50) && bridge.settle() == Groups{{31, 41}}, "拆右柱后只掉落新桥面");
    check(bridge == foundations && bridge.settle().empty(), "最终只保留两个地基");
}
