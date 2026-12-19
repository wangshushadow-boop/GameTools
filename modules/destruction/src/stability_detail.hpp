#pragma once
#include <gametools/destruction/load.hpp>
#include <algorithm>
#include <functional>

namespace gametools::destruction::detail {

template<class T, class Key>
bool sorted_unique(const std::vector<T>& items, Key key) {
    for (std::size_t i = 1; i < items.size(); ++i)
        if (std::invoke(key, items[i - 1]) >= std::invoke(key, items[i])) return false;
    return true;
}

template<class T, class Key>
bool sort_unique(std::vector<T>& items, Key key) {
    std::ranges::sort(items, {}, key);
    return sorted_unique(items, key);
}

template<class T, class Key>
std::size_t index_of(const std::vector<T>& items, std::uint64_t id, Key key) {
    const auto it = std::ranges::lower_bound(items, id, {}, key);
    return it != items.end() && (*it).*key == id ? static_cast<std::size_t>(it - items.begin()) : items.size();
}

// 直接销毁前也要检查即将移除的节点、接头和锚点，不可借删除跳过非法引用。
struct Graph {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;

    StabilityStatus validate() {
        if (!sort_unique(nodes, &StabilityNode::id) || !sort_unique(anchors, &Anchor::node) ||
            !sort_unique(edges, &StabilityEdge::id)) return StabilityStatus::InvalidInput;
        bool missing = false;
        for (const auto& anchor : anchors) {
            const auto i = index_of(nodes, anchor.node, &StabilityNode::id);
            if (i == nodes.size()) missing = true;
            else if (nodes[i].attachment) return StabilityStatus::InvalidInput;
        }
        for (const auto& edge : edges) {
            if (edge.a == edge.b) return StabilityStatus::InvalidInput;
            if (!std::ranges::binary_search(nodes, edge.a, {}, &StabilityNode::id) ||
                !std::ranges::binary_search(nodes, edge.b, {}, &StabilityNode::id)) missing = true;
        }
        return missing ? StabilityStatus::MissingReference : StabilityStatus::Success;
    }
};

// 供连锁失效在每轮复用已校验、排序的图。
StabilityResult solve_stability(const Graph& graph, std::span<const ConnectionId> broken);
LoadResult solve_load(const StabilityResult& stability,
                      const std::vector<NodeLoad>& loads, const std::vector<EdgeCapacity>& capacities);

} // namespace gametools::destruction::detail
