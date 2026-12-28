#include <gametools/building/replacement.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "replacement_test.cpp:%d\n", line); ++failures; }
    };
    using Status = ChangeStatus;
    constexpr auto max_id = std::numeric_limits<std::uint64_t>::max();
    const SlotId old_slots[]{2, 1}, new_slots[]{3, 2}, taken[]{1, 2, 4};
    const Socket old[]{{{0, 0}, {}, 10, 2, SocketUse::Structural, 2, 2}};
    std::array<Socket, 2> neighbors{{
        {{20, 1}, {}, 10, -2, SocketUse::Structural, 2, 2},
        {{20, 0}, {}, 10, -2, SocketUse::Structural, 1, 1}
    }};
    std::array<IncidentJoint, 2> edges{{
        {8, {0, 0}, {20, 1}}, {0, {0, 0}, {20, 0}}
    }};
    PartSnapshot current{{0, old_slots, old}, neighbors, edges};
    std::array<Socket, 1> sockets{{{{max_id, 5}, {}, 10, 2, SocketUse::Structural, 2}}};
    PlacedPart next{max_id, new_slots, sockets};
    std::array<JointRemap, 2> remap{{{8, 1, {max_id, 5}}, {0, max_id, {max_id, 5}}}};
    const auto before = neighbors;
    const auto result = plan_replacement(current, next, remap, taken);
    check(result.status == Status::Success && neighbors == before && sockets[0].used == 0, __LINE__);
    check(result.released == std::vector<SlotId>{1} && result.added == std::vector<SlotId>{3} &&
          result.removed_joints == std::vector<std::uint64_t>{0, 8} &&
          result.recheck_neighbors == std::vector<std::uint64_t>{20} &&
          result.preserved == std::vector<JointRemap>{remap[1], remap[0]} &&
          result.added_joints == std::vector<IncidentJoint>{
              {1, {max_id, 5}, {20, 1}}, {max_id, {max_id, 5}, {20, 0}}}, __LINE__);
    std::ranges::reverse(edges);
    std::ranges::reverse(remap);
    check(plan_replacement(current, next, remap, taken) == result, __LINE__);
    const auto removed = plan_removal(current);
    check(removed.status == Status::Success && removed.released == std::vector<SlotId>{1, 2} &&
          removed.added.empty() && removed.added_joints.empty() &&
          removed.recheck_neighbors == result.recheck_neighbors &&
          removed.removed_joints == result.removed_joints, __LINE__);

    // 乱序输入使用相同的共有槽。改建只输出有序集合差，拆除释放全部旧槽。
    const SlotId many_old[]{max_id, 5, 0, 2}, many_new[]{7, 2, 0, 3}, used_slots[]{5, 2, max_id, 0};
    auto wide = current;
    wide.part.slots = many_old;
    auto changed = result;
    changed.released = {5, max_id};
    changed.added = {3, 7};
    check(plan_replacement(wide, {max_id, many_new, sockets}, remap, used_slots) == changed, __LINE__);
    check(plan_removal(wide).released == std::vector<SlotId>{0, 2, 5, max_id}, __LINE__);
    changed.released.clear();
    changed.added.clear();
    check(plan_replacement(wide, {max_id, used_slots, sockets}, remap, used_slots) == changed, __LINE__);

    const auto reject = [&](std::span<const JointRemap> mapping, std::span<const SlotId> used,
                            Status status, int line) {
        const auto original = sockets;
        const auto links = edges;
        check(plan_replacement(current, next, mapping, used) == PartChange{status} &&
              edges == links && neighbors == before && sockets == original, line);
    };
    const SlotId blocked[]{1, 2, 3}, incomplete[]{2};
    // 重复槽属于输入格式错误，应优先于关联边引用缺失。
    const SlotId duplicate[]{2, 1, 2};
    current.neighbors = std::span(neighbors).first(1);
    current.part.slots = duplicate;
    reject(remap, taken, Status::InvalidInput, __LINE__);
    check(plan_removal(current) == PartChange{Status::InvalidInput}, __LINE__);
    current.part.slots = old_slots;
    reject(remap, taken, Status::MissingReference, __LINE__);
    current.neighbors = neighbors;
    next.slots = duplicate;
    reject(remap, taken, Status::InvalidInput, __LINE__);
    next.slots = new_slots;
    for (auto use : {SocketUse::Decoration, SocketUse::Attachment}) {
        sockets[0].use = use;
        reject(remap, taken, Status::Incompatible, __LINE__);
    }
    // 两端组合用途不变时，允许替换端本身从承重变为挂接。
    neighbors[0].use = neighbors[1].use = SocketUse::Attachment;
    check(plan_replacement(current, next, remap, taken) == result, __LINE__);
    // 第二条必保边的用途改变，优先于新端点满额。
    neighbors[0].use = SocketUse::Structural;
    sockets[0].capacity = 1;
    check(plan_replacement(current, next, remap, taken) == PartChange{Status::Incompatible}, __LINE__);
    sockets[0].capacity = 2;
    neighbors = before;
    sockets[0].use = SocketUse::Structural;
    reject(remap, blocked, Status::Occupied, __LINE__);
    reject(remap, incomplete, Status::IncompleteData, __LINE__);
    current.cut = true;
    reject(remap, taken, Status::CutPart, __LINE__);
    reject(remap, blocked, Status::CutPart, __LINE__);
    reject(remap, incomplete, Status::IncompleteData, __LINE__);
    check(plan_removal(current) == removed, __LINE__);
    current.cut = false;
    current.joints = std::span(edges).first(1);
    reject(remap, taken, Status::IncompleteData, __LINE__);
    check(plan_removal(current) == PartChange{Status::IncompleteData}, __LINE__);
    current.joints = edges;
    auto first = std::span(remap).first(1);
    reject(first, taken, Status::RequiredJoint, __LINE__);
    edges[1].required = false;
    const auto optional = plan_replacement(current, next, first, taken);
    check(optional.status == Status::Success && optional.added_joints.size() == 1, __LINE__);
    sockets[0].capacity = 1;
    // 第一条边能重接，最后一条才超过容量。失败时连已计算的槽位差也必须丢弃。
    check(plan_replacement(current, next, first, taken) == optional, __LINE__);
    reject(remap, taken, Status::Capacity, __LINE__);
    sockets[0].type = 2;
    reject(remap, taken, Status::Incompatible, __LINE__);
    remap[1].new_local.number = 2;
    reject(remap, taken, Status::MissingReference, __LINE__);
    remap[1].new_id = 0;
    reject(remap, taken, Status::InvalidInput, __LINE__);
    return failures != 0;
}
