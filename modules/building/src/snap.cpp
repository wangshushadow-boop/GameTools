#include <gametools/building/snap.hpp>
#include "socket_rules.hpp"
#include <limits>
#include <utility>

namespace gametools::building {
namespace {

constexpr auto low = std::numeric_limits<std::int64_t>::min();
constexpr auto high = std::numeric_limits<std::int64_t>::max();

bool subtract(std::int64_t point, std::int64_t offset, std::int64_t& origin) {
    if ((offset < 0 && point > high + offset) || (offset > 0 && point < low + offset)) return false;
    origin = point - offset;
    return true;
}

bool collect_keys(std::span<const Socket> sockets, std::vector<SocketKey>& keys) {
    keys.clear();
    keys.reserve(sockets.size());
    for (const auto& socket : sockets) {
        if (!detail::valid_socket(socket)) return false;
        keys.push_back(socket.key);
    }
    std::ranges::sort(keys);
    return std::ranges::adjacent_find(keys) == keys.end();
}

} // namespace

PoseResult generate_poses(std::span<const OrientedTemplate> templates, std::span<const Socket> nearby) {
    std::vector<SocketKey> existing, keys;
    if (!collect_keys(nearby, existing)) return {SocketStatus::InvalidInput};
    std::vector<OrientedTemplate> shapes(templates.begin(), templates.end());
    const auto key = [](const auto& s) { return std::pair{s.template_id, s.orientation}; };
    std::ranges::sort(shapes, {}, key);
    std::optional<std::uint64_t> instance;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto& shape = shapes[i];
        if (i && key(shapes[i - 1]) == key(shape)) return {SocketStatus::InvalidInput};
        if (!i || shapes[i - 1].template_id != shape.template_id) instance.reset();
        if (!collect_keys(shape.sockets, keys)) return {SocketStatus::InvalidInput};
        if (keys.empty()) continue;
        const auto id = keys.front().instance;
        if (keys.back().instance != id || (instance && *instance != id) ||
            std::ranges::binary_search(existing, id, {}, &SocketKey::instance))
            return {SocketStatus::InvalidInput};
        instance = id;
    }

    // 每个朝向复用连续的配对数组，按原点归并，避免按每个候选反复分配临时节点。
    PoseResult result{SocketStatus::Success};
    std::vector<std::pair<GridPoint, SocketPair>> matches;
    for (const auto& shape : shapes) {
        matches.clear();
        GridPoint minimum{}, maximum{};
        for (const auto& socket : shape.sockets) {
            for (int i = 0; i < 3; ++i) {
                minimum[i] = std::min(minimum[i], socket.position[i]);
                maximum[i] = std::max(maximum[i], socket.position[i]);
            }
        }
        for (const auto& socket : shape.sockets) {
            for (const auto& target : nearby) {
                if (detail::conflict(socket, target)) continue;
                GridPoint origin;
                for (int i = 0; i < 3; ++i) {
                    if (!subtract(target.position[i], socket.position[i], origin[i]) ||
                        origin[i] < low - minimum[i] || origin[i] > high - maximum[i])
                        return {SocketStatus::CoordinateOverflow};
                }
                matches.emplace_back(origin, detail::pair_of(socket, target));
            }
        }
        std::ranges::sort(matches);
        for (std::size_t start = 0; start < matches.size();) {
            const auto& origin = matches[start].first;
            auto end = start + 1;
            while (end < matches.size() && matches[end].first == origin) ++end;
            auto& pose = result.poses.emplace_back(shape.template_id, shape.orientation, origin);
            pose.pairs.reserve(end - start);
            while (start < end) pose.pairs.push_back(matches[start++].second);
        }
    }
    return result;
}

} // namespace gametools::building
