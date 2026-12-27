#include "stability_detail.hpp"
#include <utility>

namespace gametools::destruction {
namespace {

// 优先按已知行号读入，调用方可独立打乱属性表。即将移除的对象同样必须通过校验。
template<class T, class Row, class Key>
bool align_rows(std::span<const T> input, std::vector<T>& output, Key key,
                const std::vector<Row>& rows, const std::vector<std::size_t>& order) {
    if (input.size() == rows.size()) {
        output.resize(rows.size());
        std::size_t i = 0;
        for (; i < rows.size(); ++i) {
            const auto& item = input[order[i]];
            if (item.*key != rows[i].id) break;
            output[i] = item;
        }
        if (i == rows.size()) return true;
    }
    output.assign(input.begin(), input.end());
    return detail::sort_unique(output, key);
}

} // namespace

StabilityStatus detail::Graph::reset(std::span<const Anchor> anchors, std::span<const NodeLoad> weights,
                                     std::span<const EdgeCapacity> limits) {
    const auto valid = reset(anchors);
    if (valid == StabilityStatus::InvalidInput ||
        !align_rows(weights, loads, &NodeLoad::node, nodes, node_order) ||
        !align_rows(limits, capacities, &EdgeCapacity::edge, edges, edge_order)) return StabilityStatus::InvalidInput;
    if (!std::ranges::equal(nodes, loads, {}, &StabilityNode::id, &NodeLoad::node) ||
        !std::ranges::equal(edges, capacities, {}, &StabilityEdge::id, &EdgeCapacity::edge))
        return StabilityStatus::MissingReference;
    return valid;
}

StructureCheck detail::Graph::pass(bool preview) {
    ++stats.passes;
    StructureCheck full{propagate(false)};
    if (!preview || full.support.detached_groups.empty())
        full.load = work.solve(full.support, loads, capacities, paths);
    if (compare_branches) {
        // 对照沿用同一轮的活动图，在恢复全部成员后按 ID 独立分载。只保留当前轮明细。
        StructureCheck trial{propagate(true)};
        if (!preview || trial.support.detached_groups.empty())
            trial.load = work.solve(trial.support, loads, capacities, {});
        if (trial != full) ++stats.differences;
    }
    return full;
}

StructureSolver::StructureSolver(bool compare_branches) : graph_(std::make_unique<detail::Graph>()) {
    graph_->compare_branches = compare_branches;
}

StructureSolver::~StructureSolver() = default;

StabilityStatus StructureSolver::prepare(std::span<const StabilityNode> nodes, std::span<const StabilityEdge> edges) {
    return graph_->prepare(nodes, edges);
}

StructureStats StructureSolver::stats() const noexcept {
    return graph_->stats;
}

std::size_t StructureSolver::reserved_bytes() const noexcept {
    const auto& g = *graph_;
    const auto bytes = []<class T>(const std::vector<T>& v) { return v.capacity()*sizeof(T); };
    return sizeof(g) + bytes(g.nodes) + bytes(g.edges) + bytes(g.node_order) + bytes(g.edge_order) +
           bytes(g.first) + bytes(g.ends) + bytes(g.arcs) + bytes(g.flags) + bytes(g.cut) + bytes(g.labels) +
           bytes(g.loads) + bytes(g.capacities) + bytes(g.heap) + bytes(g.queue) +
           bytes(g.paths) + bytes(g.branches) + g.work.reserved_bytes();
}

StructureCheck StructureSolver::inspect(std::span<const Anchor> anchors, std::span<const NodeLoad> loads,
                                        std::span<const EdgeCapacity> capacities) {
    const auto status = graph_->reset(anchors, loads, capacities);
    if (status != StabilityStatus::Success) return {{status}};
    return graph_->pass(true);
}

CollapsePlan StructureSolver::collapse(std::span<const Anchor> anchors, std::span<const NodeLoad> loads,
                                       std::span<const EdgeCapacity> capacities, std::span<const NodeId> destroyed,
                                       std::span<const ConnectionId> broken, std::size_t max_rounds) {
    using S = CollapseStatus;
    auto& g = *graph_;
    const auto status = g.reset(anchors, loads, capacities);
    if (status == StabilityStatus::InvalidInput) return {S::InvalidInput};
    if (status != StabilityStatus::Success) return {S::MissingReference};

    CollapsePlan plan{S::Success};
    if (!destroyed.empty()) {
        for (auto id : destroyed) {
            const auto i = detail::index_of(g.nodes, id, &StabilityNode::id);
            if (i == g.nodes.size()) return {S::MissingReference};
            if (!g.flags[i].gone) g.remove(i);
        }
        for (std::size_t i = 0; i < g.nodes.size(); ++i)
            if (g.flags[i].gone) plan.destroyed.push_back(g.nodes[i].id);
    }
    if (!destroyed.empty() || !broken.empty()) {
        if (!g.cut_edges(broken)) return {S::MissingReference};
        for (std::size_t i = 0; i < g.edges.size(); ++i)
            if (g.cut[i]) plan.broken.push_back(g.edges[i].id);
    }

    for (std::size_t step = 0; step < max_rounds; ++step) {
        auto [support, load] = g.pass(false);
        if (load.status == LoadStatus::Overflow) return {S::Overflow};
        if (load.status == LoadStatus::MissingReference) return {S::MissingReference};
        if (load.status != LoadStatus::Success) return {S::InvalidInput};
        const bool settled = load.overloaded_nodes.empty() && load.overloaded_edges.empty();
        if (!settled || !support.detached_groups.empty()) {
            auto& round = plan.rounds.emplace_back();
            round.separated = std::move(support.separated);
            round.detached_groups = std::move(support.detached_groups);
            round.overloaded_nodes = std::move(load.overloaded_nodes);
            round.overloaded_edges = std::move(load.overloaded_edges);
        }
        if (settled) {
            for (const auto& state : support.states)
                if (state.reachable) plan.remaining.push_back(state.node);
            return plan;
        }

        auto& round = plan.rounds.back();
        // 失稳件只移交一次。撤锚与禁入分两轮处理，非锚件的物理边仍参与脱落分组。
        if (!round.detached_groups.empty()) {
            for (std::size_t i = 0; i < g.nodes.size(); ++i)
                if (!support.states[i].reachable && !g.flags[i].gone) g.remove(i);
        }
        if (!g.cut_edges(round.overloaded_edges)) return {S::MissingReference};
        for (auto id : round.overloaded_nodes) {
            auto& node = g.flags[detail::index_of(g.nodes, id, &StabilityNode::id)];
            if (node.anchor) {
                round.revoked_anchors.push_back(id);
                node.anchor.reset();
            } else node.blocked = true;
        }
    }
    return {S::Incomplete};
}

CollapsePlan plan_collapse(std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
                           std::span<const StabilityEdge> edges, std::span<const NodeLoad> loads,
                           std::span<const EdgeCapacity> capacities, std::span<const NodeId> destroyed,
                           std::span<const ConnectionId> broken, std::size_t max_rounds) {
    StructureSolver solver;
    if (solver.prepare(nodes, edges) == StabilityStatus::InvalidInput) return {CollapseStatus::InvalidInput};
    return solver.collapse(anchors, loads, capacities, destroyed, broken, max_rounds);
}

} // namespace gametools::destruction
