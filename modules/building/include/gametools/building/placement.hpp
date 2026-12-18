#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace gametools::building {

using SlotId = std::uint64_t;
using LocalPoint = std::array<double, 3>;

struct PlacementRequest {
    LocalPoint target; // 与候选位置使用同一局部坐标系，单位米。
    double snap_radius;
    std::uint32_t orientation;
    std::uint32_t orientation_count;
    bool can_anchor;
};

// 调用方提供旋转后实际接触的点对。node 是对端构件，supported 表示它有有效支撑。
struct Contact {
    std::uint64_t id;
    std::uint64_t node;
    std::uint32_t required_type;
    std::uint32_t socket_type;
    bool supported;

    bool operator==(const Contact&) const = default;
};

struct Candidate {
    std::uint64_t id;
    LocalPoint position;
    std::uint32_t orientation;
    std::span<const SlotId> slots;
    std::span<const Contact> contacts;
    bool ground_contact;
};

struct Joint {
    std::uint64_t id;
    std::uint64_t node;

    bool operator==(const Joint&) const = default;
};

enum class PlacementStatus { Success, InvalidInput, InvalidOrientation, NoCandidate, Unsupported, Occupied };

struct PlacementPlan {
    PlacementStatus status;
    std::uint64_t candidate_id{};
    LocalPoint position{};
    std::uint32_t orientation{};
    bool anchored{};
    std::vector<SlotId> slots{};
    std::vector<Joint> joints{};

    bool operator==(const PlacementPlan&) const = default;
};

// 选取指定朝向和半径内最近的有支撑姿态，等距时选较小 ID。占位冲突整笔拒绝。
// 只有成功时计划有效。返回值拥有槽位和接头数据，输入快照始终不变。
[[nodiscard]] PlacementPlan plan_placement(
    const PlacementRequest& request, std::span<const Candidate> candidates, std::span<const SlotId> occupied);

} // namespace gametools::building
