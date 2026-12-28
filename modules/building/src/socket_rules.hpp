#pragma once
#include <gametools/building/socket.hpp>
#include <algorithm>
#include <optional>

namespace gametools::building::detail {

inline bool valid_socket(const Socket& s) {
    return s.direction >= -3 && s.direction <= 3 && s.direction != 0 &&
           s.use >= SocketUse::Structural && s.use <= SocketUse::Decoration &&
           s.capacity > 0 && s.used <= s.capacity;
}

// 方向、类型、用途在平移前即可判断。不同用途取传力限制更严的一方。
inline std::optional<SocketConflictReason> conflict(const Socket& a, const Socket& b) {
    if (a.type != b.type) return SocketConflictReason::Type;
    if (a.direction != -b.direction) return SocketConflictReason::Direction;
    if (a.used == a.capacity || b.used == b.capacity) return SocketConflictReason::Full;
    return std::nullopt;
}

template<class Status>
Status connect(Socket& a, Socket& b) {
    if (const auto reason = conflict(a, b))
        return *reason == SocketConflictReason::Full ? Status::Capacity : Status::Incompatible;
    ++a.used;
    ++b.used;
    return Status::Success;
}

inline SocketPair pair_of(const Socket& a, const Socket& b) {
    return {a.key, b.key, std::max(a.use, b.use)};
}

} // namespace gametools::building::detail
