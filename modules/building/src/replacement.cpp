#include <gametools/building/replacement.hpp>
#include "socket_rules.hpp"
#include <algorithm>
#include <iterator>
#include <map>
#include <set>

namespace gametools::building {
namespace {

using Status = ChangeStatus;
using Endpoints = std::map<SocketKey, Socket>;
using Edges = std::map<std::uint64_t, IncidentJoint>;

bool valid_part(const PlacedPart& part, Endpoints& endpoints, std::vector<SlotId>& slots, bool fresh) {
    slots.assign(part.slots.begin(), part.slots.end());
    std::ranges::sort(slots);
    if (slots.empty() || std::ranges::adjacent_find(slots) != slots.end()) return false;
    for (const auto& socket : part.sockets) {
        if (socket.key.instance != part.instance || !detail::valid_socket(socket) ||
            (fresh && socket.used != 0) || !endpoints.emplace(socket.key, socket).second)
            return false;
    }
    return true;
}

// 只在副本里释放关联边。旧件端点必须全部归零，邻件可以还连着其他构件。
Status detach(const PartSnapshot& current, Endpoints& local, Endpoints& neighbors, Edges& edges, PartChange& change) {
    if (!valid_part(current.part, local, change.released, false)) return Status::InvalidInput;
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
    return change;
}

PartChange plan_replacement(const PartSnapshot& current, const PlacedPart& next,
                            std::span<const JointRemap> mapping, std::span<const SlotId> occupied) {
    PartChange change{Status::Success};
    Endpoints fresh, local, neighbors;
    Edges edges;
    std::vector<SlotId> requested;
    std::vector<SlotId> taken(occupied.begin(), occupied.end());
    std::ranges::sort(taken);
    if (current.part.instance == next.instance || !valid_part(next, fresh, requested, true) ||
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
    // 拆除计划已收集有序旧槽。改建时只检查新增槽的占位，共有槽不释放。
    if (!std::ranges::includes(taken, change.released)) return {Status::IncompleteData};
    if (current.cut) return {Status::CutPart};
    std::ranges::set_difference(requested, change.released, std::back_inserter(change.added));
    for (auto slot : change.added)
        if (std::ranges::binary_search(taken, slot)) return {Status::Occupied};
    std::erase_if(change.released, [&](SlotId slot) { return std::ranges::binary_search(requested, slot); });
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
