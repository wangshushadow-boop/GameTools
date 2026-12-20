#pragma once
#include <gametools/building/placement.hpp>
#include <gametools/building/socket.hpp>

namespace gametools::building {

struct PlacedPart {
    std::uint64_t instance;
    std::span<const SlotId> slots;
    std::span<const Socket> sockets;
};

struct IncidentJoint {
    std::uint64_t id;
    SocketKey local, neighbor;
    bool required = true;
    auto operator<=>(const IncidentJoint&) const = default;
};

struct PartSnapshot {
    PlacedPart part;
    std::span<const Socket> neighbors;
    std::span<const IncidentJoint> joints;
    bool cut = false; // 改形后首版仅允许整件拆除。
};

struct JointRemap {
    std::uint64_t old_id;
    std::uint64_t new_id;
    SocketKey new_local;
    auto operator<=>(const JointRemap&) const = default;
};

enum class ChangeStatus {
    Success, InvalidInput, MissingReference, IncompleteData, CutPart, Occupied,
    RequiredJoint, Incompatible, Capacity
};

struct PartChange {
    ChangeStatus status;
    std::vector<SlotId> released{}, added{};
    std::vector<std::uint64_t> removed_joints{}, recheck_neighbors{};
    std::vector<JointRemap> preserved{};
    std::vector<IncidentJoint> added_joints{};
    bool operator==(const PartChange&) const = default;
};

// 读取目标全部关联边；occupied 为含旧件的完整占位集合。返回槽位的集合差。
[[nodiscard]] PartChange plan_replacement(const PartSnapshot& current, const PlacedPart& next,
                                          std::span<const JointRemap> mapping,
                                          std::span<const SlotId> occupied);

[[nodiscard]] PartChange plan_removal(const PartSnapshot& current);

} // namespace gametools::building
