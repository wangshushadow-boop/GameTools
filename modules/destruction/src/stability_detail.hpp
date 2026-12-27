#pragma once
#include <gametools/destruction/solver.hpp>
#include "load_detail.hpp"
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

// 稀疏编号只在拓扑变化时转为连续下标。输入次序也保留，便于线性核对和重排同序的载荷表。
struct Graph {
    using Index = std::size_t;
    static constexpr Index end = static_cast<Index>(-1);
    struct Ends { Index a, b; };
    struct Arc { Index to, edge, next; };
    struct NodeState {
        std::optional<std::uint64_t> anchor;
        bool gone{}, blocked{};
    };
    struct Visit {
        Index node;
        std::uint64_t budget;
        Index hops;
        bool operator<(const Visit& other) const {
            return budget != other.budget ? budget < other.budget : hops > other.hops;
        }
    };

    StabilityStatus status = StabilityStatus::InvalidInput;
    std::vector<StabilityNode> nodes;
    std::vector<StabilityEdge> edges;
    std::vector<Index> node_order, edge_order, first;
    std::vector<Ends> ends;
    std::vector<Arc> arcs;

    // 每次请求刷新锚点、重量和容量。每轮只屏蔽退出节点和断边，不改索引或压缩数组。
    std::vector<NodeState> flags;
    std::vector<unsigned char> cut;
    std::vector<NodeLoad> loads;
    std::vector<EdgeCapacity> capacities;
    std::vector<Visit> heap;
    std::vector<Index> queue, labels;
    std::vector<PathIndex> paths, branches;
    LoadWorkspace work;
    StructureStats stats;
    bool compare_branches = false;

    StabilityStatus prepare(std::span<const StabilityNode> input_nodes, std::span<const StabilityEdge> input_edges);
    StabilityStatus reset(std::span<const Anchor> anchors);
    StabilityStatus reset(std::span<const Anchor> anchors, std::span<const NodeLoad> weights,
                          std::span<const EdgeCapacity> limits);
    void peel_branches();
    void group_detached(StabilityResult& result);
    StabilityResult propagate(bool fold);
    StructureCheck pass(bool preview);
    bool cut_edges(std::span<const ConnectionId> broken);

    template<class F>
    void neighbors(Index from, F visit) const {
        for (auto i = first[from]; i != end; i = arcs[i].next) {
            const auto& arc = arcs[i];
            if (!cut[arc.edge]) visit(arc.to, arc.edge);
        }
    }

    void remove(Index node) {
        flags[node].gone = true;
        neighbors(node, [&](Index, Index edge) { cut[edge] = 1; });
    }
};

} // namespace gametools::destruction::detail
