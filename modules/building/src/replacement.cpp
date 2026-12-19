#include <gametools/building/replacement.hpp>
#include "socket_rules.hpp"
#include <map>
#include <set>

namespace gametools::building {
namespace {

using Status = ChangeStatus;
using Endpoints = std::map<SocketKey, Socket>;
using Edges = std::map<std::uint64_t, IncidentJoint>;

bool valid_part(const PlacedPart& part, Endpoints& endpoints, bool fresh) {
    if (part.slots.empty() || std::set<SlotId>(part.slots.begin(), part.slots.end()).size() != part.slots.size())
        return false;
    for (const auto& socket : part.sockets) {
        if (socket.key.instance != part.instance || !detail::valid_socket(socket) ||
            (fresh && socket.used != 0) || !endpoints.emplace(socket.key, socket).second)
            return false;
    }
    return true;
}

// 只在副本里释放关联边。旧件端点必须全部归零，邻件可以还连着其他构件。
Status detach(const PartSnapshot& current, Endpoints& local, Endpoints& neighbors, Edges& edges, PartChange& change) {
    if (!valid_part(current.part, local, false)) return Status::InvalidInput;
    for (const auto& socket : current.neighbors) {
        if (socket.key.instance == current.part.instance || !detail::valid_socket(socket) ||
            !neighbors.emplace(socket.key, socket).second) return Status::InvalidInput;
    }
    std::set<std::pair<SocketKey, SocketKey>> seen;
    for (const auto& joint : current.joints) {
        if (!edges.emplace(joint.id, joint).second || !seen.emplace(joint.local, joint.neighbor).second)
            return Status::InvalidInput;
    }
    for (const auto& [id, joint] : edges) {
        if (!local.contains(joint.local) || !neighbors.contains(joint.neighbor)) return Status::MissingReference;
    }
    for (const auto& [id, joint] : edges) {
        auto& a = local.at(joint.local);
        auto& b = neighbors.at(joint.neighbor);
        if (!a.used || !b.used) return Status::IncompleteData;
        --a.used;
        --b.used;
        if (a.position != b.position || detail::conflict(a, b)) return Status::InvalidInput;
        change.removed_joints.push_back(id);
        change.recheck_neighbors.push_back(b.key.instance);
    }
    for (const auto& [key, socket] : local)
        if (socket.used) return Status::IncompleteData;
    std::ranges::sort(change.recheck_neighbors);
    const auto duplicates = std::ranges::unique(change.recheck_neighbors);
    change.recheck_neighbors.erase(duplicates.begin(), duplicates.end());
    return Status::Success;
}

} // namespace

PartChange plan_removal(const PartSnapshot& current) {
    PartChange change{Status::Success};
    Endpoints local, neighbors;
    Edges edges;
    if (const auto status = detach(current, local, neighbors, edges, change); status != Status::Success) return {status};
    change.released.assign(current.part.slots.begin(), current.part.slots.end());
    std::ranges::sort(change.released);
    return change;
}

PartChange plan_replacement(const PartSnapshot& current, const PlacedPart& next,
                            std::span<const JointRemap> mapping, std::span<const SlotId> occupied) {
    PartChange change{Status::Success};
    Endpoints fresh, local, neighbors;
    Edges edges;
    std::vector<SlotId> taken(occupied.begin(), occupied.end());
    std::ranges::sort(taken);
    if (current.part.instance == next.instance || !valid_part(next, fresh, true) ||
        std::ranges::adjacent_find(taken) != taken.end()) return {Status::InvalidInput};
    for (const auto& neighbor : current.neighbors)
        if (neighbor.key.instance == next.instance) return {Status::InvalidInput};

    std::map<std::uint64_t, JointRemap> by_old;
    std::set<std::uint64_t> new_ids;
    for (const auto& entry : mapping) {
        if (!by_old.emplace(entry.old_id, entry).second || !new_ids.insert(entry.new_id).second)
            return {Status::InvalidInput};
    }
    for (const auto& joint : current.joints)
        if (new_ids.contains(joint.id)) return {Status::InvalidInput};
    if (const auto status = detach(current, local, neighbors, edges, change); status != Status::Success) return {status};
    std::set<std::pair<SocketKey, SocketKey>> pairs;
    for (const auto& [id, entry] : by_old) {
        if (!edges.contains(id) || !fresh.contains(entry.new_local)) return {Status::MissingReference};
        if (!pairs.emplace(entry.new_local, edges.at(id).neighbor).second) return {Status::InvalidInput};
    }
    std::set<SlotId> old(current.part.slots.begin(), current.part.slots.end());
    if (!std::ranges::includes(taken, old)) return {Status::IncompleteData};
    if (current.cut) return {Status::CutPart};
    for (auto slot : next.slots) {
        if (old.erase(slot)) continue;
        if (std::ranges::binary_search(taken, slot)) return {Status::Occupied};
        change.added.push_back(slot);
    }
    change.released.assign(old.begin(), old.end());
    std::ranges::sort(change.added);
    for (const auto& [id, joint] : edges) {
        const auto it = by_old.find(id);
        if (it == by_old.end()) {
            if (joint.required) return {Status::RequiredJoint};
            continue;
        }
        const auto& entry = it->second;
        auto& a = fresh.at(entry.new_local);
        auto& b = neighbors.at(joint.neighbor);
        if (a.position != b.position) return {Status::Incompatible};
        // 必保边两端组合后的用途须保持一致，防止梁柱改为仅挂接或装饰。
        if (joint.required && detail::pair_of(a, b).use != detail::pair_of(local.at(joint.local), b).use)
            return {Status::Incompatible};
        if (const auto reason = detail::conflict(a, b))
            return {*reason == SocketConflictReason::Full ? Status::Capacity : Status::Incompatible};
        ++a.used;
        ++b.used;
        change.preserved.push_back(entry);
        change.added_joints.push_back({entry.new_id, entry.new_local, b.key, joint.required});
    }
    std::ranges::sort(change.added_joints);
    return change;
}

} // namespace gametools::building
