#include <gametools/destruction/support.hpp>
#include <algorithm>
#include <cstddef>
#include <utility>

namespace gametools::destruction {

SupportResult analyze_support(std::span<const NodeId> nodes, std::span<const NodeId> anchors,
                              std::span<const Connection> connections, std::span<const ConnectionId> broken) {
    using Index = std::size_t;
    const SupportResult invalid{SupportStatus::InvalidInput, {}};

    // 稀疏 ID 映射到连续下标，按节点升序寻找新分组。
    std::vector<NodeId> ids(nodes.begin(), nodes.end());
    std::ranges::sort(ids);
    if (std::ranges::adjacent_find(ids) != ids.end()) return invalid;
    const auto index_of = [&](NodeId id) {
        const auto it = std::ranges::lower_bound(ids, id);
        return it != ids.end() && *it == id ? static_cast<Index>(it - ids.begin()) : ids.size();
    };

    std::vector<Connection> edges(connections.begin(), connections.end());
    std::ranges::sort(edges, {}, &Connection::id);
    if (std::ranges::adjacent_find(edges, {}, &Connection::id) != edges.end()) return invalid;
    std::vector<bool> cut(edges.size());
    for (const auto id : broken) {
        const auto it = std::ranges::lower_bound(edges, id, {}, &Connection::id);
        if (it == edges.end() || it->id != id) return invalid;
        cut[it - edges.begin()] = true;
    }

    // 所有邻接项共用一段存储，避免每个节点都单独分配容器。
    struct Arc { Index to, next; };
    constexpr Index end = static_cast<Index>(-1);
    std::vector<Index> first(ids.size(), end);
    std::vector<Arc> arcs;
    arcs.reserve(2 * edges.size());
    const auto link = [&](Index from, Index to) {
        arcs.push_back({to, first[from]});
        first[from] = arcs.size() - 1;
    };
    for (Index i = 0; i < edges.size(); ++i) {
        const auto a = index_of(edges[i].a);
        const auto b = index_of(edges[i].b);
        if (a == ids.size() || b == ids.size() || a == b) return invalid;
        if (cut[i]) continue;
        link(a, b);
        link(b, a);
    }

    std::vector<bool> visited(ids.size());
    std::vector<Index> queue;
    queue.reserve(ids.size());
    const auto enqueue = [&](Index node) {
        if (visited[node]) return;
        visited[node] = true;
        queue.push_back(node);
    };
    const auto traverse = [&] {
        for (Index i = 0; i < queue.size(); ++i) {
            for (Index arc = first[queue[i]]; arc != end; arc = arcs[arc].next) {
                enqueue(arcs[arc].to);
            }
        }
    };

    // 从全部固定点同时出发，剩余节点按仍完好的连接分组。
    for (const auto id : anchors) {
        const auto node = index_of(id);
        if (node == ids.size()) return invalid;
        enqueue(node);
    }
    traverse();

    SupportResult result{SupportStatus::Success, {}};
    for (Index node = 0; node < ids.size(); ++node) {
        if (visited[node]) continue;
        queue.clear();
        enqueue(node);
        traverse();
        auto& group = result.detached_groups.emplace_back();
        group.reserve(queue.size());
        for (const auto member : queue) group.push_back(ids[member]);
        std::ranges::sort(group);
    }
    return result;
}

IsolationPlan isolate_node(std::span<const NodeId> nodes, std::span<const Connection> connections, NodeId target) {
    if (std::ranges::find(nodes, target) == nodes.end()) return {SupportStatus::InvalidInput, {}, {}};
    std::vector<ConnectionId> cuts;
    for (const auto& edge : connections)
        if (edge.a == target || edge.b == target) cuts.push_back(edge.id);
    auto result = analyze_support(nodes, {}, connections, cuts);
    if (result.status != SupportStatus::Success) return {result.status, {}, {}};
    return {result.status, std::move(cuts), std::move(result.detached_groups)};
}

} // namespace gametools::destruction
