#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace gametools::destruction {

using NodeId = std::uint64_t;
using ConnectionId = std::uint64_t;

struct Connection {
    ConnectionId id;
    NodeId a;
    NodeId b;

    bool operator==(const Connection&) const = default;
};

enum class SupportStatus { Success, InvalidInput };

struct SupportResult {
    SupportStatus status;
    // 组内按节点 ID 升序，组间按最小节点 ID 升序。
    std::vector<std::vector<NodeId>> detached_groups;
};

// 在只读无向图中忽略 broken 指定的连接，返回所有无法到达任何固定点的连通组。
// 节点和连接 ID 各自唯一。重复固定点和断边按一次处理，非法引用或自环整批拒绝。
[[nodiscard]] SupportResult analyze_support(
    std::span<const NodeId> nodes, std::span<const NodeId> anchors,
    std::span<const Connection> connections, std::span<const ConnectionId> broken = {});

struct IsolationPlan {
    SupportStatus status;
    std::vector<ConnectionId> cuts;
    std::vector<std::vector<NodeId>> groups;
};

// 切断目标的全部接头，保留目标本身。断边按输入顺序返回，分组顺序与支撑分析一致。
[[nodiscard]] IsolationPlan isolate_node(std::span<const NodeId> nodes,
                                         std::span<const Connection> connections, NodeId target);

} // namespace gametools::destruction
