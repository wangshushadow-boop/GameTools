#include <gametools/building/batch.hpp>
#include "socket_rules.hpp"
#include <map>
#include <set>

namespace gametools::building {

BatchPlan plan_batch(std::span<const BatchPart> parts, std::span<const BatchJoint> joints,
                     std::span<const Socket> world, std::span<const SlotId> occupied) {
    using Status = BatchStatus;
    using Space = EndpointSpace;
    BatchPlan plan{Status::Success};
    plan.parts.assign(parts.begin(), parts.end());
    plan.joints.assign(joints.begin(), joints.end());
    std::ranges::sort(plan.parts, {}, &BatchPart::local_id);
    std::ranges::sort(plan.joints, {}, &BatchJoint::id);
    if (std::ranges::adjacent_find(plan.parts, {}, &BatchPart::local_id) != plan.parts.end() ||
        std::ranges::adjacent_find(plan.joints, {}, &BatchJoint::id) != plan.joints.end())
        return {Status::InvalidInput};

    std::map<BatchEndpoint, Socket> endpoints;
    std::vector<SlotId> taken(occupied.begin(), occupied.end());
    std::ranges::sort(taken);
    if (std::ranges::adjacent_find(taken) != taken.end()) return {Status::InvalidInput};
    for (const auto& socket : world) {
        if (!detail::valid_socket(socket) ||
            !endpoints.emplace(BatchEndpoint{Space::World, socket.key}, socket).second)
            return {Status::InvalidInput};
    }
    std::vector<SlotId> requested;
    for (auto& part : plan.parts) {
        std::ranges::sort(part.slots);
        std::ranges::sort(part.sockets, {}, &Socket::key);
        if (part.slots.empty() || std::ranges::adjacent_find(part.slots) != part.slots.end())
            return {Status::InvalidInput};
        requested.insert(requested.end(), part.slots.begin(), part.slots.end());
        for (const auto& socket : part.sockets) {
            if (socket.key.instance != part.local_id || socket.used != 0 || !detail::valid_socket(socket) ||
                !endpoints.emplace(BatchEndpoint{Space::Local, socket.key}, socket).second)
                return {Status::InvalidInput};
        }
    }

    // 统一端点顺序，以端点对判重；同一对实例上的不同接头仍然独立。
    std::set<std::pair<BatchEndpoint, BatchEndpoint>> seen;
    bool missing = false;
    for (auto& joint : plan.joints) {
        auto& [id, a, b] = joint;
        if (b < a) std::swap(a, b);
        if (a.space != Space::Local || (b.space != Space::Local && b.space != Space::World) ||
            (b.space == Space::Local && a.key.instance == b.key.instance) || !seen.emplace(a, b).second)
            return {Status::InvalidInput};
        if (!endpoints.contains(a) || !endpoints.contains(b)) missing = true;
    }
    if (missing) return {Status::MissingReference};
    std::ranges::sort(requested);
    if (std::ranges::adjacent_find(requested) != requested.end() ||
        std::ranges::any_of(requested, [&](SlotId id) { return std::ranges::binary_search(taken, id); }))
        return {Status::Occupied};
    for (const auto& joint : plan.joints) {
        auto& a = endpoints.at(joint.a);
        auto& b = endpoints.at(joint.b);
        if (a.position != b.position) return {Status::Incompatible};
        if (const auto reason = detail::conflict(a, b))
            return {*reason == SocketConflictReason::Full ? Status::Capacity : Status::Incompatible};
        ++a.used;
        ++b.used;
    }
    return plan;
}

} // namespace gametools::building
