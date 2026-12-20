#pragma once
#include <gametools/destruction/load.hpp>

namespace gametools::destruction {

struct CollapseRound {
    std::vector<ConnectionId> separated{};
    std::vector<std::vector<NodeId>> detached_groups{};
    std::vector<NodeId> overloaded_nodes{};
    std::vector<ConnectionId> overloaded_edges{};
    std::vector<NodeId> revoked_anchors{};
    bool operator==(const CollapseRound&) const = default;
};

enum class CollapseStatus { Success, InvalidInput, MissingReference, Overflow, Incomplete };

struct CollapsePlan {
    CollapseStatus status;
    std::vector<NodeId> destroyed{};
    std::vector<ConnectionId> broken{}; // 直接打断以及随直接销毁一并删除的连接。
    std::vector<CollapseRound> rounds{};
    std::vector<NodeId> remaining{};
    bool operator==(const CollapsePlan&) const = default;
};

// 只读接收损毁前完整静态图和本次直接损毁。未收敛时没有任何可提交的差量。
[[nodiscard]] CollapsePlan plan_collapse(
    std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
    std::span<const StabilityEdge> edges, std::span<const NodeLoad> loads,
    std::span<const EdgeCapacity> capacities, std::span<const NodeId> destroyed,
    std::span<const ConnectionId> broken, std::size_t max_rounds);

} // namespace gametools::destruction
