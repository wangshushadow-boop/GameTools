#include "stability_detail.hpp"
#include <limits>
#include <queue>
#include <utility>

namespace gametools::destruction {
namespace {

struct Visit {
    std::size_t node;
    std::uint64_t budget;
    std::size_t hops;

    bool operator<(const Visit& other) const {
        if (budget != other.budget) return budget < other.budget;
        return hops > other.hops;
    }
};

} // namespace

StabilityResult detail::solve_stability(const Graph& graph, std::span<const ConnectionId> broken) {
    const auto& [nodes, anchors, edges] = graph;
    std::vector<bool> cut(edges.size());
    for (const auto id : broken) {
        const auto i = index_of(edges, id, &StabilityEdge::id);
        if (i == edges.size()) return {StabilityStatus::MissingReference};
        cut[i] = true;
    }

    StabilityResult result{StabilityStatus::Success};
    auto& states = result.states;
    states.reserve(nodes.size());
    for (const auto& node : nodes) states.push_back({node.id});
    std::priority_queue<Visit> queue;
    for (const auto& anchor : anchors) {
        const auto i = index_of(nodes, anchor.node, &StabilityNode::id);
        states[i] = {anchor.node, true, anchor.budget, 0};
        queue.push({i, anchor.budget, 0});
    }

    // 传播图只保存允许方向，分组仍使用完整物理边。
    struct Arc { std::size_t to, next; std::uint64_t loss; };
    constexpr auto end = std::numeric_limits<std::size_t>::max();
    std::vector<std::size_t> first(nodes.size(), end);
    std::vector<Arc> arcs;
    arcs.reserve(edges.size() * 2);
    auto link = [&](std::size_t from, std::size_t to, std::optional<std::uint64_t> loss) {
        if (!loss || nodes[from].attachment || states[to].reachable) return;
        arcs.push_back({to, first[from], *loss});
        first[from] = arcs.size() - 1;
    };
    std::vector<std::pair<std::size_t, std::size_t>> ends;
    ends.reserve(edges.size());
    result.edge_ids.reserve(edges.size());
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto& edge = edges[i];
        result.edge_ids.push_back(edge.id);
        if (cut[i]) continue;
        const auto a = index_of(nodes, edge.a, &StabilityNode::id);
        const auto b = index_of(nodes, edge.b, &StabilityNode::id);
        ends.emplace_back(a, b);
        link(a, b, edge.a_to_b);
        link(b, a, edge.b_to_a);
    }
    while (!queue.empty()) {
        const auto [from, budget, hops] = queue.top();
        queue.pop();
        if (states[from].remaining != budget || states[from].hops != hops) continue;
        for (auto index = first[from]; index != end; index = arcs[index].next) {
            const auto& arc = arcs[index];
            if (budget < arc.loss) continue;
            const auto remaining = budget - arc.loss;
            auto& target = states[arc.to];
            if (target.reachable && (remaining < target.remaining ||
                (remaining == target.remaining && hops + 1 >= target.hops))) continue;
            target = {target.node, true, remaining, hops + 1};
            queue.push({arc.to, remaining, hops + 1});
        }
    }

    // 保留全部同分、同跳数路径。平行接头各自参与分载。
    auto collect = [&](ConnectionId id, std::size_t from, std::size_t to, std::optional<std::uint64_t> loss) {
        const auto& u = states[from];
        const auto& v = states[to];
        if (loss && !nodes[from].attachment && u.hops + 1 == v.hops &&
            u.remaining >= *loss && u.remaining - *loss == v.remaining)
            result.paths.push_back({id, u.node, v.node});
    };
    std::vector<NodeId> loose;
    for (const auto& state : states)
        if (!state.reachable) loose.push_back(state.node);
    std::vector<Connection> physical;
    std::size_t active = 0;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        if (cut[i]) continue;
        const auto& edge = edges[i];
        const auto [a, b] = ends[active++];
        if (states[a].reachable != states[b].reachable) {
            result.separated.push_back(edge.id);
        } else if (!states[a].reachable) {
            physical.push_back({edge.id, edge.a, edge.b});
        } else {
            collect(edge.id, a, b, edge.a_to_b);
            collect(edge.id, b, a, edge.b_to_a);
        }
    }
    if (!loose.empty()) result.detached_groups = analyze_support(loose, {}, physical).detached_groups;
    return result;
}

StabilityResult analyze_stability(std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
                                  std::span<const StabilityEdge> edges, std::span<const ConnectionId> broken) {
    detail::Graph graph{{nodes.begin(), nodes.end()}, {anchors.begin(), anchors.end()}, {edges.begin(), edges.end()}};
    const auto status = graph.validate();
    if (status != StabilityStatus::Success) return {status};
    return detail::solve_stability(graph, broken);
}

} // namespace gametools::destruction
