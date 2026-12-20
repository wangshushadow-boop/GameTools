#pragma once
#include <gametools/destruction/support.hpp>
#include <cstddef>
#include <optional>

namespace gametools::destruction {

struct StabilityNode {
    NodeId id;
    bool attachment = false; // 挂件只能接收支撑，不能锚定。
    bool operator==(const StabilityNode&) const = default;
};

struct Anchor {
    NodeId node;
    std::uint64_t budget;
    bool operator==(const Anchor&) const = default;
};

// 每个方向独立给出传播损耗。空值表示禁止传播，双空表示仅有物理连接。
struct StabilityEdge {
    ConnectionId id;
    NodeId a, b;
    std::optional<std::uint64_t> a_to_b;
    std::optional<std::uint64_t> b_to_a;
    bool operator==(const StabilityEdge&) const = default;
};

struct StabilityState {
    NodeId node;
    bool reachable{};
    std::uint64_t remaining{};
    std::size_t hops{};
    bool operator==(const StabilityState&) const = default;
};

// 从上游到下游的最优支撑边。分载时载荷沿相反方向传回。
struct SupportPath {
    ConnectionId edge;
    NodeId upstream, downstream;
    bool operator==(const SupportPath&) const = default;
};

enum class StabilityStatus { Success, InvalidInput, MissingReference };

struct StabilityResult {
    StabilityStatus status;
    std::vector<StabilityState> states{};
    std::vector<SupportPath> paths{};
    std::vector<ConnectionId> separated{};
    std::vector<std::vector<NodeId>> detached_groups{};
    std::vector<ConnectionId> edge_ids{}; // 原图全部连接，供分载校验容量表。
    bool operator==(const StabilityResult&) const = default;
};

// 固定源预算锁定，其他节点优先最大剩余预算，再取最少跳数。零预算仍有效。
[[nodiscard]] StabilityResult analyze_stability(
    std::span<const StabilityNode> nodes, std::span<const Anchor> anchors,
    std::span<const StabilityEdge> edges, std::span<const ConnectionId> broken = {});

} // namespace gametools::destruction
