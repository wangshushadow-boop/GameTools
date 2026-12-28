#pragma once
#include <gametools/destruction/support.hpp>
#include <algorithm>
#include <cstddef>

namespace gametools::destruction::detail {

inline std::size_t find_id(const std::vector<std::uint64_t>& ids, std::uint64_t id) {
    const auto it = std::ranges::lower_bound(ids, id);
    return it != ids.end() && *it == id ? static_cast<std::size_t>(it - ids.begin()) : ids.size();
}

// 节点编号已升序排列，调用方只枚举完好连接的邻居。
SupportResult traverse_support(const std::vector<NodeId>& ids, std::span<const NodeId> anchors,
                               auto& visited, std::vector<std::size_t>& queue, const auto& neighbors) {
    visited.assign(ids.size(), false);
    queue.clear();
    queue.reserve(ids.size());
    const auto visit = [&](std::size_t node) {
        if (visited[node]) return;
        visited[node] = true;
        queue.push_back(node);
    };
    const auto walk = [&] {
        for (std::size_t i = 0; i < queue.size(); ++i) neighbors(queue[i], visit);
    };

    // 先标记全部有支撑的节点，再按各组最小编号依次收集脱落组。
    for (auto id : anchors) {
        const auto node = find_id(ids, id);
        if (node == ids.size()) return {SupportStatus::InvalidInput, {}};
        visit(node);
    }
    walk();
    SupportResult result{SupportStatus::Success, {}};
    for (std::size_t node = 0; node < ids.size(); ++node) {
        if (visited[node]) continue;
        queue.clear();
        visit(node);
        walk();
        auto& group = result.detached_groups.emplace_back();
        group.reserve(queue.size());
        for (auto member : queue) group.push_back(ids[member]);
        std::ranges::sort(group);
    }
    return result;
}

} // namespace gametools::destruction::detail
