#pragma once
#include <gametools/destruction/stability.hpp>

namespace gametools::destruction {

// 自重、容量和输出载荷均为整数牛顿。
struct NodeLoad {
    NodeId node;
    std::uint64_t weight, capacity;
    bool operator==(const NodeLoad&) const = default;
};

struct EdgeCapacity {
    ConnectionId edge;
    std::uint64_t capacity;
    bool operator==(const EdgeCapacity&) const = default;
};

struct LoadValue {
    std::uint64_t id, load;
    bool operator==(const LoadValue&) const = default;
};

enum class LoadStatus { Success, InvalidInput, MissingReference, Overflow };

struct LoadResult {
    LoadStatus status;
    std::vector<LoadValue> nodes{}, edges{};
    std::vector<NodeId> overloaded_nodes{};
    std::vector<ConnectionId> overloaded_edges{};
    bool operator==(const LoadResult&) const = default;
};

// 按最优支撑边逆跳数均分，余量优先分配给连接 ID 小的边。只报告超载。
[[nodiscard]] LoadResult analyze_load(
    const StabilityResult& stability, std::span<const NodeLoad> nodes, std::span<const EdgeCapacity> edges);

} // namespace gametools::destruction
