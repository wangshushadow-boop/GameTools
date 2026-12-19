#include "stability_detail.hpp"
#include <limits>

namespace gametools::destruction {

LoadResult detail::solve_load(const StabilityResult& stability,
                              const std::vector<NodeLoad>& loads, const std::vector<EdgeCapacity>& capacities) {
    const auto& states = stability.states;
    const auto& paths = stability.paths;
    const auto& ids = stability.edge_ids;
    if (stability.status != StabilityStatus::Success || !sorted_unique(states, &StabilityState::node) ||
        !sorted_unique(ids, std::identity{}) || !sorted_unique(paths, &SupportPath::edge))
        return {LoadStatus::InvalidInput};
    for (const auto& state : states) {
        if (state.hops >= states.size() || (!state.reachable && (state.hops || state.remaining)))
            return {LoadStatus::InvalidInput};
    }

    // 每条最优路径按其下游节点串起。倒序头插保证分余数时按连接 ID 升序遍历。
    struct Link { std::size_t parent, edge, next; };
    std::vector<Link> links(paths.size());
    std::vector<std::size_t> first(states.size(), paths.size()), count(states.size());
    bool missing = false;
    for (std::size_t i = paths.size(); i-- > 0;) {
        const auto& path = paths[i];
        if (path.upstream == path.downstream) return {LoadStatus::InvalidInput};
        const auto up = index_of(states, path.upstream, &StabilityState::node);
        const auto down = index_of(states, path.downstream, &StabilityState::node);
        const auto edge = index_of(capacities, path.edge, &EdgeCapacity::edge);
        if (up == states.size() || down == states.size() || edge == capacities.size()) {
            missing = true;
            continue;
        }
        if (!states[up].reachable || !states[down].reachable || states[up].hops + 1 != states[down].hops ||
            states[up].remaining < states[down].remaining) return {LoadStatus::InvalidInput};
        links[i] = {up, edge, first[down]};
        first[down] = i;
        ++count[down];
    }
    if (missing || !std::ranges::equal(states, loads, {}, &StabilityState::node, &NodeLoad::node) ||
        !std::ranges::equal(ids, capacities, {}, std::identity{}, &EdgeCapacity::edge))
        return {LoadStatus::MissingReference};

    LoadResult result{LoadStatus::Success};
    result.nodes.reserve(states.size());
    result.edges.reserve(ids.size());
    for (auto edge : ids) result.edges.push_back({edge, 0});
    std::vector<std::size_t> order;
    order.reserve(states.size());
    for (std::size_t i = 0; i < states.size(); ++i) {
        result.nodes.push_back({states[i].node, states[i].reachable ? loads[i].weight : 0});
        if (states[i].hops == 0) continue;
        if (!count[i]) return {LoadStatus::MissingReference};
        order.push_back(i);
    }
    std::ranges::sort(order, std::greater{}, [&](auto i) { return states[i].hops; });
    for (auto i : order) {
        const auto load = result.nodes[i].load;
        const auto share = load / count[i];
        auto remainder = load % count[i];
        for (auto k = first[i]; k != paths.size(); k = links[k].next) {
            const auto part = share + (remainder != 0);
            if (remainder) --remainder;
            auto& upstream = result.nodes[links[k].parent].load;
            if (part > std::numeric_limits<std::uint64_t>::max() - upstream) return {LoadStatus::Overflow};
            upstream += part;
            result.edges[links[k].edge].load = part;
        }
    }
    for (std::size_t i = 0; i < loads.size(); ++i)
        if (result.nodes[i].load > loads[i].capacity) result.overloaded_nodes.push_back(loads[i].node);
    for (std::size_t i = 0; i < capacities.size(); ++i)
        if (result.edges[i].load > capacities[i].capacity) result.overloaded_edges.push_back(ids[i]);
    return result;
}

LoadResult analyze_load(const StabilityResult& stability,
                        std::span<const NodeLoad> nodes, std::span<const EdgeCapacity> edges) {
    std::vector<NodeLoad> loads(nodes.begin(), nodes.end());
    std::vector<EdgeCapacity> capacities(edges.begin(), edges.end());
    if (!detail::sort_unique(loads, &NodeLoad::node) || !detail::sort_unique(capacities, &EdgeCapacity::edge))
        return {LoadStatus::InvalidInput};
    return detail::solve_load(stability, loads, capacities);
}

} // namespace gametools::destruction
