#include <gametools/destruction/topology.hpp>
#include <algorithm>
#include <numeric>

namespace gametools::destruction {
namespace {

std::size_t find_id(const std::vector<std::uint64_t>& ids, std::uint64_t id) {
    const auto it = std::ranges::lower_bound(ids, id);
    return it != ids.end() && *it == id ? static_cast<std::size_t>(it - ids.begin()) : ids.size();
}

} // namespace

std::optional<SupportTopology> SupportTopology::build(
    std::uint64_t version, std::span<const NodeId> nodes, std::span<const Connection> connections) {
    SupportTopology graph(version);
    auto& ids = graph.ids_;
    ids.assign(nodes.begin(), nodes.end());
    std::ranges::sort(ids);
    if (std::ranges::adjacent_find(ids) != ids.end()) return std::nullopt;
    std::vector<Connection> sorted(connections.begin(), connections.end());
    std::ranges::sort(sorted, {}, &Connection::id);
    if (sorted.size() > graph.neighbors_.max_size() / 2) return std::nullopt;

    // 对端点只做一遍稀疏 ID 转换。每个节点的邻接项连续存放。
    auto& offsets = graph.offsets_;
    offsets.resize(ids.size() + 1);
    graph.edges_.reserve(sorted.size());
    for (auto& e : sorted) {
        if (!graph.edges_.empty() && graph.edges_.back() == e.id) return std::nullopt;
        graph.edges_.push_back(e.id);
        e.a = find_id(ids, e.a);
        e.b = find_id(ids, e.b);
        if (e.a == e.b || e.a == ids.size() || e.b == ids.size()) return std::nullopt;
        ++offsets[e.a + 1];
        ++offsets[e.b + 1];
    }
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    auto cursor = offsets;
    graph.neighbors_.resize(sorted.size() * 2);
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        const auto& e = sorted[i];
        graph.neighbors_[cursor[e.a]++] = {static_cast<std::size_t>(e.b), i};
        graph.neighbors_[cursor[e.b]++] = {static_cast<std::size_t>(e.a), i};
    }
    return graph;
}

SupportResult SupportTopology::analyze(std::uint64_t version, std::span<const NodeId> anchors,
                                       std::span<const ConnectionId> broken, SupportWorkspace& work) const {
    constexpr auto invalid = SupportStatus::InvalidInput;
    if (version != version_ || offsets_.empty()) return {invalid, {}};
    work.cut_.assign(edges_.size(), 0);
    for (auto id : broken) {
        const auto i = find_id(edges_, id);
        if (i == edges_.size()) return {invalid, {}};
        work.cut_[i] = 1;
    }
    auto& queue = work.queue_;
    queue.clear();
    queue.reserve(ids_.size());
    work.visited_.assign(ids_.size(), 0);
    auto visit = [&](std::size_t i) {
        if (work.visited_[i]) return;
        work.visited_[i] = 1;
        queue.push_back(i);
    };
    auto walk = [&] {
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const auto u = queue[i];
            for (auto j = offsets_[u]; j < offsets_[u + 1]; ++j) {
                const auto arc = neighbors_[j];
                if (!work.cut_[arc.edge]) visit(arc.to);
            }
        }
    };
    for (auto id : anchors) {
        const auto i = find_id(ids_, id);
        if (i == ids_.size()) return {invalid, {}};
        visit(i);
    }
    walk();
    SupportResult result{SupportStatus::Success, {}};
    for (std::size_t i = 0; i < ids_.size(); ++i) {
        if (work.visited_[i]) continue;
        queue.clear();
        visit(i);
        walk();
        auto& group = result.detached_groups.emplace_back();
        group.reserve(queue.size());
        for (auto j : queue) group.push_back(ids_[j]);
        std::ranges::sort(group);
    }
    return result;
}

std::size_t SupportTopology::reserved_bytes() const noexcept {
    return ids_.capacity() * sizeof(NodeId) + edges_.capacity() * sizeof(ConnectionId) +
           offsets_.capacity() * sizeof(std::size_t) + neighbors_.capacity() * sizeof(Arc);
}

std::size_t SupportWorkspace::reserved_bytes() const noexcept {
    return cut_.capacity() + visited_.capacity() + queue_.capacity() * sizeof(std::size_t);
}

} // namespace gametools::destruction
