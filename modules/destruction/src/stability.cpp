#include "stability_detail.hpp"
#include <numeric>

namespace gametools::destruction {
namespace {

template<class T>
bool matches(std::span<const T> input, const std::vector<T>& sorted, const std::vector<std::size_t>& order) {
    if (input.size() != sorted.size()) return false;
    for (std::size_t i = 0; i < order.size(); ++i)
        if (sorted[i] != input[order[i]]) return false;
    return true;
}

template<class T>
bool index_rows(std::span<const T> input, std::vector<T>& sorted, std::vector<std::size_t>& order) {
    order.resize(input.size());
    std::iota(order.begin(), order.end(), std::size_t{});
    if (!std::ranges::is_sorted(input, {}, &T::id))
        std::ranges::sort(order, {}, [&](auto i) { return input[i].id; });
    sorted.resize(input.size());
    for (std::size_t i = 0; i < order.size(); ++i) sorted[i] = input[order[i]];
    return detail::sorted_unique(sorted, &T::id);
}

} // namespace

StabilityStatus detail::Graph::prepare(std::span<const StabilityNode> input_nodes,
                                       std::span<const StabilityEdge> input_edges) {
    stats = {};
    if (status == StabilityStatus::Success && matches(input_nodes, nodes, node_order) &&
        matches(input_edges, edges, edge_order)) {
        stats.reused = true;
        return status;
    }
    status = StabilityStatus::InvalidInput;
    if (!index_rows(input_nodes, nodes, node_order) || !index_rows(input_edges, edges, edge_order) ||
        edges.size() > arcs.max_size()/2) return status;
    first.assign(nodes.size(), end);
    ends.resize(edges.size());
    arcs.clear();
    arcs.reserve(2*edges.size());
    const auto link = [&](Index from, Index to, Index edge) {
        arcs.push_back({to, edge, first[from]});
        first[from] = arcs.size()-1;
    };
    status = StabilityStatus::Success;
    for (Index i = 0; i < edges.size(); ++i) {
        const auto& edge = edges[i];
        if (edge.a == edge.b) return status = StabilityStatus::InvalidInput;
        const auto a = index_of(nodes, edge.a, &StabilityNode::id);
        const auto b = index_of(nodes, edge.b, &StabilityNode::id);
        if (a == nodes.size() || b == nodes.size()) {
            status = StabilityStatus::MissingReference;
            continue;
        }
        ends[i] = {a, b};
        link(a, b, i);
        link(b, a, i);
    }
    return status;
}

StabilityStatus detail::Graph::reset(std::span<const Anchor> anchors) {
    stats = {stats.reused};
    if (status == StabilityStatus::InvalidInput) return status;
    flags.assign(nodes.size(), {});
    cut.assign(edges.size(), 0);
    bool missing = false;
    for (const auto& anchor : anchors) {
        const auto i = index_of(nodes, anchor.node, &StabilityNode::id);
        if (i == nodes.size()) {
            missing = true;
            continue;
        }
        if (nodes[i].attachment || flags[i].anchor) return StabilityStatus::InvalidInput;
        flags[i].anchor = anchor.budget;
    }
    if (!missing) return status;
    // 未知的锚点也不能重复定义，定义错误优先于缺少引用。
    std::vector<Anchor> sorted(anchors.begin(), anchors.end());
    return sort_unique(sorted, &Anchor::node) ? StabilityStatus::MissingReference : StabilityStatus::InvalidInput;
}

bool detail::Graph::cut_edges(std::span<const ConnectionId> broken) {
    for (auto id : broken) {
        const auto i = index_of(edges, id, &StabilityEdge::id);
        if (i == edges.size()) return false;
        cut[i] = 1;
    }
    return true;
}

void detail::Graph::peel_branches() {
    // 无锚的单接口树只能从父边获得支撑。每轮按完好物理边重新确定边界，平行边和环留在核心。
    auto& degree = labels;
    degree.assign(nodes.size(), 0);
    for (Index i = 0; i < edges.size(); ++i) {
        if (cut[i]) continue;
        ++degree[ends[i].a];
        ++degree[ends[i].b];
    }
    queue.clear();
    branches.clear();
    for (Index i = 0; i < nodes.size(); ++i)
        if (degree[i] == 1 && !flags[i].anchor) queue.push_back(i);
    for (Index k = 0; k < queue.size(); ++k) {
        const auto child = queue[k];
        if (degree[child] != 1) continue;
        degree[child] = end;
        neighbors(child, [&](Index parent, Index edge) {
            if (degree[parent] == end) return;
            branches.push_back({parent, child, edge});
            if (--degree[parent] == 1 && !flags[parent].anchor) queue.push_back(parent);
        });
    }
    stats.folded += branches.size();
}

void detail::Graph::group_detached(StabilityResult& result) {
    const auto& states = result.states;
    // 失稳组沿物理连接遍历，方向、预算和挂件限制仅影响支撑传播。
    labels.assign(nodes.size(), end);
    for (Index i = 0; i < nodes.size(); ++i) {
        if (flags[i].gone || states[i].reachable || labels[i] != end) continue;
        queue.clear();
        queue.push_back(i);
        labels[i] = result.detached_groups.size();
        for (Index k = 0; k < queue.size(); ++k) {
            neighbors(queue[k], [&](Index to, Index) {
                if (labels[to] != end || states[to].reachable) return;
                labels[to] = labels[i];
                queue.push_back(to);
            });
        }
        result.detached_groups.emplace_back().reserve(queue.size());
    }
    // 按原编号回填，免去逐组排序。
    for (Index i = 0; i < labels.size(); ++i)
        if (labels[i] != end) result.detached_groups[labels[i]].push_back(nodes[i].id);
}

StabilityResult detail::Graph::propagate(bool fold) {
    StabilityResult result{StabilityStatus::Success};
    auto& states = result.states;
    states.reserve(nodes.size());
    heap.clear();
    for (Index i = 0; i < nodes.size(); ++i) {
        states.push_back({nodes[i].id});
        if (!flags[i].gone && flags[i].anchor) {
            states.back() = {nodes[i].id, true, *flags[i].anchor, 0};
            heap.push_back({i, *flags[i].anchor, 0});
        }
    }

    if (fold) peel_branches();
    const auto relax = [&](Index from, Index to, Index edge) {
        const auto& u = states[from];
        auto& v = states[to];
        if (!u.reachable || nodes[from].attachment || flags[to].anchor || flags[to].blocked) return false;
        const auto loss = ends[edge].a == from ? edges[edge].a_to_b : edges[edge].b_to_a;
        if (!loss || u.remaining < *loss) return false;
        const auto remaining = u.remaining - *loss;
        if (v.reachable && (remaining < v.remaining ||
            (remaining == v.remaining && u.hops + 1 >= v.hops))) return false;
        v = {v.node, true, remaining, u.hops + 1};
        return true;
    };
    const auto spread = [&](Index from, auto enqueue) {
        neighbors(from, [&](Index to, Index edge) {
            if ((fold && labels[to] == end) || !relax(from, to, edge)) return;
            enqueue(to);
        });
    };
    // 零预算只允许零损耗，首次到达即为最少跳数。分支对照仍走通用优先队列。
    if (!fold && std::ranges::all_of(heap, [](const Visit& v) { return v.budget == 0; })) {
        queue.clear();
        for (const auto& source : heap) queue.push_back(source.node);
        for (Index i = 0; i < queue.size(); ++i)
            spread(queue[i], [&](Index to) { queue.push_back(to); });
    } else {
        std::make_heap(heap.begin(), heap.end());
        while (!heap.empty()) {
            std::pop_heap(heap.begin(), heap.end());
            const auto [from, budget, hops] = heap.back();
            heap.pop_back();
            if (states[from].remaining != budget || states[from].hops != hops) continue;
            spread(from, [&](Index to) {
                heap.push_back({to, states[to].remaining, states[to].hops});
                std::push_heap(heap.begin(), heap.end());
            });
        }
    }
    if (fold)
        for (auto i = branches.size(); i-- > 0;)
            relax(branches[i].up, branches[i].down, branches[i].edge);

    // 仍按真实接头编号收集全部同分、同跳数路径，保留边界载荷和内部失效次序。
    paths.clear();
    const auto collect = [&](Index i, Index from, Index to, std::optional<std::uint64_t> loss) {
        const auto& u = states[from];
        const auto& v = states[to];
        if (loss && !nodes[from].attachment && u.hops + 1 == v.hops &&
            u.remaining >= *loss && u.remaining - *loss == v.remaining) {
            result.paths.push_back({edges[i].id, u.node, v.node});
            if (!fold) paths.push_back({from, to, i});
        }
    };
    result.edge_ids.reserve(edges.size());
    for (Index i = 0; i < edges.size(); ++i) {
        const auto& edge = edges[i];
        result.edge_ids.push_back(edge.id);
        if (cut[i]) continue;
        const auto [a, b] = ends[i];
        if (states[a].reachable != states[b].reachable) result.separated.push_back(edge.id);
        else if (states[a].reachable) {
            collect(i, a, b, edge.a_to_b);
            collect(i, b, a, edge.b_to_a);
        }
    }

    group_detached(result);
    return result;
}

StabilityResult analyze_stability(std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
                                  std::span<const StabilityEdge> edges, std::span<const ConnectionId> broken) {
    detail::Graph graph;
    graph.prepare(nodes, edges);
    const auto status = graph.reset(anchors);
    if (status != StabilityStatus::Success) return {status};
    if (!graph.cut_edges(broken)) return {StabilityStatus::MissingReference};
    return graph.propagate(false);
}

} // namespace gametools::destruction
