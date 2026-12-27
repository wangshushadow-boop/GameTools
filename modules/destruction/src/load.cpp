#include "stability_detail.hpp"
#include <limits>

namespace gametools::destruction {

std::size_t detail::LoadWorkspace::reserved_bytes() const noexcept {
    return links.capacity()*sizeof(Link) + rows.capacity()*sizeof(Row) + levels.capacity()*sizeof(std::size_t);
}

LoadResult detail::LoadWorkspace::solve(const StabilityResult& stability, const std::vector<NodeLoad>& loads,
                                        const std::vector<EdgeCapacity>& capacities, const std::vector<PathIndex>* indices) {
    const auto& states = stability.states;
    const auto& paths = stability.paths;
    const auto& ids = stability.edge_ids;
    if (stability.status != StabilityStatus::Success || (indices && indices->size() != paths.size()))
        return {LoadStatus::InvalidInput};
    if (!indices && (!sorted_unique(states, &StabilityState::node) || !sorted_unique(ids, std::identity{}) ||
                     !sorted_unique(paths, &SupportPath::edge)))
        return {LoadStatus::InvalidInput};
    std::size_t depth = 0;
    for (const auto& state : states) {
        if (state.hops >= states.size() || (!state.reachable && (state.hops || state.remaining)))
            return {LoadStatus::InvalidInput};
        depth = std::max(depth, state.hops);
    }

    // 每条最优路径按其下游节点串起。倒序头插保证分余数时按连接 ID 升序遍历。
    links.resize(paths.size());
    rows.assign(states.size(), {paths.size(), 0, 0});
    bool missing = false;
    for (std::size_t i = paths.size(); i-- > 0;) {
        const auto& path = paths[i];
        if (path.upstream == path.downstream) return {LoadStatus::InvalidInput};
        const auto [up, down, edge] = indices ? (*indices)[i] : PathIndex{
            index_of(states, path.upstream, &StabilityState::node),
            index_of(states, path.downstream, &StabilityState::node),
            index_of(capacities, path.edge, &EdgeCapacity::edge)};
        if (up >= states.size() || down >= states.size() || edge >= capacities.size()) {
            missing = true;
            continue;
        }
        if (states[up].node != path.upstream || states[down].node != path.downstream || capacities[edge].edge != path.edge ||
            !states[up].reachable || !states[down].reachable || states[up].hops + 1 != states[down].hops ||
            states[up].remaining < states[down].remaining) return {LoadStatus::InvalidInput};
        links[i] = {up, edge, rows[down].first};
        rows[down].first = i;
        ++rows[down].count;
    }
    if (missing || states.size() != loads.size() || ids.size() != capacities.size())
        return {LoadStatus::MissingReference};
    if (!indices && (!std::ranges::equal(states, loads, {}, &StabilityState::node, &NodeLoad::node) ||
                     !std::ranges::equal(ids, capacities, {}, std::identity{}, &EdgeCapacity::edge)))
        return {LoadStatus::MissingReference};

    LoadResult result{LoadStatus::Success};
    result.nodes.reserve(states.size());
    result.edges.reserve(ids.size());
    for (auto edge : ids) result.edges.push_back({edge, 0});
    // 每条路径只向上一跳传力。同跳节点互不依赖，直接分桶后从最深层回传。
    levels.assign(depth, states.size());
    for (std::size_t i = 0; i < states.size(); ++i) {
        result.nodes.push_back({states[i].node, states[i].reachable ? loads[i].weight : 0});
        if (states[i].hops == 0) continue;
        if (!rows[i].count) return {LoadStatus::MissingReference};
        auto& head = levels[states[i].hops - 1];
        rows[i].next = head;
        head = i;
    }
    for (std::size_t h = depth; h-- > 0;)
    for (auto i = levels[h]; i != states.size(); i = rows[i].next) {
        const auto load = result.nodes[i].load;
        const auto share = load / rows[i].count;
        auto remainder = load % rows[i].count;
        for (auto k = rows[i].first; k != paths.size(); k = links[k].next) {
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
    return detail::LoadWorkspace{}.solve(stability, loads, capacities);
}

} // namespace gametools::destruction
