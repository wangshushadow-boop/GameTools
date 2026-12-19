#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <span>
#include <vector>

namespace gametools::building {

using GridPoint = std::array<std::int64_t, 3>;

struct SocketKey {
    std::uint64_t instance;
    std::uint64_t number;
    auto operator<=>(const SocketKey&) const = default;
};

enum class SocketUse { Structural, Attachment, Decoration };

struct Socket {
    SocketKey key;
    GridPoint position;
    std::uint32_t type;
    int direction; // ±1、±2、±3 分别表示 X、Y、Z 的正负方向。
    SocketUse use = SocketUse::Structural;
    std::uint32_t capacity = 1;
    std::uint32_t used = 0;
    bool operator==(const Socket&) const = default;
};

struct SocketPair {
    SocketKey a, b;
    SocketUse use;
    auto operator<=>(const SocketPair&) const = default;
};

enum class SocketStatus { Success, InvalidInput, CoordinateOverflow };
enum class SocketConflictReason { SameInstance, Type, Direction, Full };

struct SocketConflict {
    SocketKey a, b;
    SocketConflictReason reason;
    auto operator<=>(const SocketConflict&) const = default;
};

struct SocketMatches {
    SocketStatus status;
    std::vector<SocketPair> pairs{};
    std::vector<SocketConflict> conflicts{};
    bool operator==(const SocketMatches&) const = default;
};

// 只比较两组间同坐标的端点。候选互为备选，使用者显式选边后再检查合计容量。
[[nodiscard]] SocketMatches match_sockets(std::span<const Socket> a, std::span<const Socket> b);

} // namespace gametools::building
