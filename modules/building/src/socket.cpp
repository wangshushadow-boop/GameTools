#include <gametools/building/socket.hpp>
#include "socket_rules.hpp"
#include <map>
#include <set>

namespace gametools::building {

SocketMatches match_sockets(std::span<const Socket> a, std::span<const Socket> b) {
    std::set<SocketKey> keys;
    for (auto group : {a, b})
        for (const auto& socket : group)
            if (!detail::valid_socket(socket) || !keys.insert(socket.key).second)
                return {SocketStatus::InvalidInput};

    std::multimap<GridPoint, const Socket*> nearby;
    for (const auto& target : b) nearby.emplace(target.position, &target);
    SocketMatches result{SocketStatus::Success};
    for (const auto& source : a) {
        const auto [first, last] = nearby.equal_range(source.position);
        for (auto it = first; it != last; ++it) {
            const auto& target = *it->second;
            auto reason = detail::conflict(source, target);
            if (source.key.instance == target.key.instance) reason = SocketConflictReason::SameInstance;
            if (reason) result.conflicts.push_back({source.key, target.key, *reason});
            else result.pairs.push_back(detail::pair_of(source, target));
        }
    }
    std::ranges::sort(result.pairs);
    std::ranges::sort(result.conflicts);
    return result;
}

} // namespace gametools::building
