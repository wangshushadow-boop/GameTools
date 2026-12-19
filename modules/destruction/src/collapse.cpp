#include <gametools/destruction/collapse.hpp>
#include "stability_detail.hpp"
#include <utility>

namespace gametools::destruction {
namespace {

std::vector<std::uint64_t> sorted_ids(std::span<const std::uint64_t> ids) {
    std::vector<std::uint64_t> result(ids.begin(), ids.end());
    std::ranges::sort(result);
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

struct Structure {
    detail::Graph graph;
    std::vector<NodeLoad> loads;
    std::vector<EdgeCapacity> capacities;

    // 同步压缩属性表，保留排序与一一对应关系。
    void remove(const std::vector<NodeId>& nodes, const std::vector<ConnectionId>& edges) {
        const auto gone = [&](NodeId id) { return std::ranges::binary_search(nodes, id); };
        std::erase_if(graph.anchors, [&](const Anchor& anchor) { return gone(anchor.node); });
        std::erase_if(graph.nodes, [&](const StabilityNode& n) { return gone(n.id); });
        std::erase_if(loads, [&](const NodeLoad& n) { return gone(n.node); });
        std::size_t keep = 0;
        for (std::size_t i = 0; i < graph.edges.size(); ++i) {
            const auto& edge = graph.edges[i];
            if (gone(edge.a) || gone(edge.b) || std::ranges::binary_search(edges, edge.id)) continue;
            graph.edges[keep] = edge;
            capacities[keep] = capacities[i];
            ++keep;
        }
        graph.edges.resize(keep);
        capacities.resize(keep);
    }

    // 本轮只撤销超载锚点的固定资格。其他超载件停止接收支撑，保留物理边供下一轮分组。
    bool fail_overloads(CollapseRound& round) {
        for (const auto& anchor : graph.anchors)
            if (std::ranges::binary_search(round.overloaded_nodes, anchor.node))
                round.revoked_anchors.push_back(anchor.node);
        bool changed = !round.revoked_anchors.empty() || !round.overloaded_edges.empty();
        const auto revoke = [&](NodeId id) {
            return std::ranges::binary_search(round.revoked_anchors, id);
        };
        std::erase_if(graph.anchors, [&](const Anchor& anchor) { return revoke(anchor.node); });
        const auto disable = [&](NodeId target, std::optional<std::uint64_t>& loss) {
            if (loss && !revoke(target) && std::ranges::binary_search(round.overloaded_nodes, target)) {
                loss.reset();
                changed = true;
            }
        };
        for (auto& edge : graph.edges) {
            disable(edge.b, edge.a_to_b);
            disable(edge.a, edge.b_to_a);
        }
        return changed;
    }
};

} // namespace

CollapsePlan plan_collapse(std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
                           std::span<const StabilityEdge> edges, std::span<const NodeLoad> loads,
                           std::span<const EdgeCapacity> capacities, std::span<const NodeId> destroyed,
                           std::span<const ConnectionId> broken, std::size_t max_rounds) {
    using S = CollapseStatus;
    Structure data{{{nodes.begin(), nodes.end()}, {anchors.begin(), anchors.end()}, {edges.begin(), edges.end()}},
                   {loads.begin(), loads.end()}, {capacities.begin(), capacities.end()}};
    auto& graph = data.graph;
    const auto status = graph.validate();
    if (status == StabilityStatus::InvalidInput || !detail::sort_unique(data.loads, &NodeLoad::node) ||
        !detail::sort_unique(data.capacities, &EdgeCapacity::edge)) return {S::InvalidInput};
    CollapsePlan plan{S::Success};
    plan.destroyed = sorted_ids(destroyed);
    const auto cuts = sorted_ids(broken);
    if (status != StabilityStatus::Success ||
        !std::ranges::equal(graph.nodes, data.loads, {}, &StabilityNode::id, &NodeLoad::node) ||
        !std::ranges::equal(graph.edges, data.capacities, {}, &StabilityEdge::id, &EdgeCapacity::edge) ||
        !std::ranges::includes(graph.nodes, plan.destroyed, {}, &StabilityNode::id) ||
        !std::ranges::includes(graph.edges, cuts, {}, &StabilityEdge::id)) return {S::MissingReference};

    if (!plan.destroyed.empty() || !cuts.empty()) {
        for (const auto& edge : graph.edges)
            if (std::ranges::binary_search(cuts, edge.id) || std::ranges::binary_search(plan.destroyed, edge.a) ||
                std::ranges::binary_search(plan.destroyed, edge.b)) plan.broken.push_back(edge.id);
        data.remove(plan.destroyed, plan.broken);
    }

    for (std::size_t step = 0; step < max_rounds; ++step) {
        auto stability = detail::solve_stability(graph, {});
        // 本轮失稳节点的载荷在 D4 中直接排除，无须先重建一份稳定子图。
        auto load = detail::solve_load(stability, data.loads, data.capacities);
        if (load.status == LoadStatus::Overflow) return {S::Overflow};
        if (load.status == LoadStatus::MissingReference) return {S::MissingReference};
        if (load.status != LoadStatus::Success) return {S::InvalidInput};
        const bool settled = load.overloaded_nodes.empty() && load.overloaded_edges.empty();
        if (!settled || !stability.detached_groups.empty()) {
            auto& round = plan.rounds.emplace_back();
            round.separated = std::move(stability.separated);
            round.detached_groups = std::move(stability.detached_groups);
            round.overloaded_nodes = std::move(load.overloaded_nodes);
            round.overloaded_edges = std::move(load.overloaded_edges);
            if (!settled) {
                std::vector<NodeId> detached;
                for (const auto& state : stability.states)
                    if (!state.reachable) detached.push_back(state.node);
                data.remove(detached, round.overloaded_edges);
                if (!data.fail_overloads(round)) return {S::Incomplete};
            }
        }
        if (settled) {
            for (const auto& state : stability.states)
                if (state.reachable) plan.remaining.push_back(state.node);
            return plan;
        }
    }
    return {S::Incomplete};
}

} // namespace gametools::destruction
