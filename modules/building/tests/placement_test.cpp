#include <gametools/building/placement.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::building;

namespace {
using S = PlacementStatus;

bool selects_in_both_orders(double radius, Candidate a, Candidate b, std::uint64_t expected_id,
                            LocalPoint target = {}) {
    const PlacementRequest request{target, radius, 0, 1, true};
    Candidate pair[]{a, b};
    const auto plan = plan_placement(request, pair, {});
    std::ranges::reverse(pair);
    return plan.status == S::Success && plan.candidate_id == expected_id &&
           plan_placement(request, pair, {}) == plan;
}

bool check_boundary(LocalPoint point, double radius) {
    const SlotId slots[]{0};
    const Candidate pose[]{{2, point, 0, slots, {}, true}};
    const auto status = [&](double r) {
        return plan_placement({{}, r, 0, 1, true}, pose, {}).status;
    };
    // 与轴上的点精确等距。两个点分别持有较小 ID 时都应胜出。
    const Candidate axis{1, {-radius, 0, 0}, 0, slots, {}, true};
    // 正半径的相邻位模式，避免运行环境将次正规数当成零再求相邻值。
    const auto bits = std::bit_cast<std::uint64_t>(radius);
    return status(radius) == S::Success &&
           status(std::bit_cast<double>(bits - 1)) == S::NoCandidate &&
           status(std::bit_cast<double>(bits + 1)) == S::Success &&
           selects_in_both_orders(radius, axis, pose[0], 1) &&
           selects_in_both_orders(radius, {3, axis.position, 0, slots, {}, true}, pose[0], 2);
}

bool check_grid() {
    // 用整数判定球面，除以 64 后坐标和半径仍能精确表示。
    int count = 0;
    int failed = 0;
    for (int r = 1; r <= 64; ++r)
    for (int x = 0; x <= r; ++x)
    for (int y = 0; y <= r; ++y)
    for (int z = 0; z <= r; ++z) {
        if (x * x + y * y + z * z != r * r) continue;
        ++count;
        if (!check_boundary({x / 64.0, y / 64.0, z / 64.0}, r / 64.0)) {
            if (failed == 0) {
                std::fprintf(stderr, "first failure: (%d, %d, %d) / 64, radius %d / 64\n", x, y, z, r);
            }
            ++failed;
        }
    }
    if (failed || count != 1626) {
        std::fprintf(stderr, "placement grid: %d failures in %d cases\n", failed, count);
        return false;
    }
    return true;
}
} // namespace

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "placement_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const auto reject = [&](const PlacementPlan& plan, S status, int line) {
        check(plan.status == status && plan.slots.empty() && plan.joints.empty() && !plan.anchored, line);
    };

    // 空场首放必须同时具备锚定许可和有效地表接触。零半径只允许原位。
    PlacementRequest request{{2, 3, 4}, 0, 0, 4, true};
    const SlotId base_slots[]{0};
    Candidate base[]{{0, {2, 3, 4}, 0, base_slots, {}, true}};
    const auto first = plan_placement(request, base, {});
    check(first.status == S::Success && first.anchored && first.joints.empty() &&
          first.slots == std::vector<SlotId>{0} && first.position == request.target, __LINE__);
    base[0].ground_contact = false;
    reject(plan_placement(request, base, {}), S::Unsupported, __LINE__);
    base[0].ground_contact = true;
    request.can_anchor = false;
    reject(plan_placement(request, base, {}), S::Unsupported, __LINE__);
    request.can_anchor = true;
    base[0].position[1] += 0.01;
    reject(plan_placement(request, base, {}), S::NoCandidate, __LINE__);
    reject(plan_placement(request, {}, {}), S::NoCandidate, __LINE__);

    // 同一姿态下保留全部有效接头，包括同一构件的独立接头。
    std::array<SlotId, 3> slots{30, 10, 20};
    std::array<Contact, 5> contacts{{
        {9, 60, 2, 2, true}, {5, 10, 1, 2, true}, {2, 40, 1, 1, true},
        {7, 70, 1, 1, false}, {3, 40, 2, 2, true}
    }};
    const auto before_slots = slots;
    const auto before_contacts = contacts;
    request = {{0, 0, 0}, 5, 1, 4, false};
    Candidate poses[]{
        {60, {0, 0, 0}, 0, base_slots, contacts, false},
        {20, {0, 3, 4}, 1, base_slots, contacts, false},
        {10, {-3, 4, 0}, 1, slots, contacts, true}
    };
    std::array<SlotId, 2> occupied{90, 70};
    const auto before_occupied = occupied;
    const auto preview = plan_placement(request, poses, occupied);
    check(preview.status == S::Success && preview.candidate_id == 10 && preview.orientation == 1 &&
          preview.position == poses[2].position && !preview.anchored &&
          preview.slots == std::vector<SlotId>{10, 20, 30} &&
          preview.joints == std::vector<Joint>{{2, 40}, {3, 40}, {9, 60}}, __LINE__);
    check(plan_placement(request, poses, occupied) == preview, __LINE__);
    check(slots == before_slots && contacts == before_contacts && occupied == before_occupied, __LINE__);

    // 只冲突一个槽位也整批拒绝，不改选另一个空闲姿态。
    const SlotId blocked[]{90, 20};
    reject(plan_placement(request, poses, blocked), S::Occupied, __LINE__);
    check(slots == before_slots && contacts == before_contacts && blocked[1] == 20, __LINE__);
    std::ranges::reverse(poses);
    std::ranges::reverse(contacts);
    std::ranges::reverse(slots);
    std::ranges::reverse(occupied);
    check(plan_placement(request, poses, occupied) == preview, __LINE__);
    poses[1].position = {0, 0, 4};
    check(plan_placement(request, poses, occupied).candidate_id == 20, __LINE__);
    request.snap_radius = std::nextafter(4.0, 0.0);
    reject(plan_placement(request, poses, occupied), S::NoCandidate, __LINE__);

    // 最近点的类型不匹配或缺少有效支撑时，允许吸附到较远的有效点。
    request.snap_radius = 5;
    const Contact unusable[]{{1, 1, 2, 3, true}, {2, 2, 2, 2, false}};
    poses[1].contacts = unusable;
    check(plan_placement(request, poses, occupied) == preview, __LINE__);
    poses[0].contacts = unusable;
    reject(plan_placement(request, poses, occupied), S::Unsupported, __LINE__);
    request.can_anchor = true;
    poses[0].contacts = contacts;
    const auto grounded = plan_placement(request, poses, occupied);
    check(grounded.anchored && grounded.joints == preview.joints, __LINE__);

    // 每次仅破坏合法输入的一个字段，防止其他非法值掩盖漏检。
    const PlacementRequest valid{{}, 1, 0, 1, true};
    const std::array<Candidate, 1> valid_pose{{{1, {}, 0, base_slots, {}, true}}};
    check(plan_placement(valid, valid_pose, {}).status == S::Success, __LINE__);
    reject(plan_placement({{}, 1, 1, 1, true}, valid_pose, {}), S::InvalidOrientation, __LINE__);
    reject(plan_placement({{}, 1, 0, 0, true}, valid_pose, {}), S::InvalidOrientation, __LINE__);
    auto bad_orientation = valid_pose;
    bad_orientation[0].orientation = 1;
    reject(plan_placement(valid, bad_orientation, {}), S::InvalidOrientation, __LINE__);
    const Candidate duplicate_ids[]{valid_pose[0], valid_pose[0]};
    reject(plan_placement(valid, duplicate_ids, {}), S::InvalidInput, __LINE__);
    const SlotId repeated[]{11, 22, 11};
    reject(plan_placement(valid, valid_pose, repeated), S::InvalidInput, __LINE__);
    auto duplicate_slots = valid_pose;
    duplicate_slots[0].slots = repeated;
    reject(plan_placement(valid, duplicate_slots, {}), S::InvalidInput, __LINE__);
    auto no_slots = valid_pose;
    no_slots[0].slots = {};
    reject(plan_placement(valid, no_slots, {}), S::InvalidInput, __LINE__);
    const Contact repeated_contacts[]{{2, 40, 1, 1, true}, {2, 60, 2, 2, true}};
    auto duplicate_contacts = valid_pose;
    duplicate_contacts[0].contacts = repeated_contacts;
    reject(plan_placement(valid, duplicate_contacts, {}), S::InvalidInput, __LINE__);

    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double tiny = std::numeric_limits<double>::denorm_min();
    for (double bad : {-1.0, -tiny, inf, -inf, std::numeric_limits<double>::quiet_NaN()}) {
        auto invalid_radius = valid;
        invalid_radius.snap_radius = bad;
        reject(plan_placement(invalid_radius, valid_pose, {}), S::InvalidInput, __LINE__);
    }
    for (double bad : {inf, -inf, std::numeric_limits<double>::quiet_NaN()}) {
        for (std::size_t axis = 0; axis < valid.target.size(); ++axis) {
            auto invalid_target = valid;
            invalid_target.target[axis] = bad;
            reject(plan_placement(invalid_target, valid_pose, {}), S::InvalidInput, __LINE__);
            auto invalid_pose = valid_pose;
            invalid_pose[0].position[axis] = bad;
            reject(plan_placement(valid, invalid_pose, {}), S::InvalidInput, __LINE__);
        }
    }

    check(check_grid(), __LINE__);
    // 极小、常规和极大尺度下，精确球面与相邻半径的判断应相同。
    check(plan_placement({{}, -0.0, 0, 1, true}, valid_pose, {}).status == S::Success, __LINE__);
    check(check_boundary({tiny, 0, 0}, tiny), __LINE__);
    constexpr LocalPoint subnormal{4 * tiny, 8 * tiny, 19 * tiny};
    check(check_boundary(subnormal, 21 * tiny), __LINE__);
    for (double scale : {0x1p-1000, 1.0, 0x1p1000}) {
        check(check_boundary({4 * scale, 8 * scale, 19 * scale}, 21 * scale), __LINE__);
        check(check_boundary({2 * scale, 10 * scale, 11 * scale}, 15 * scale), __LINE__);
        // 仅相差一个可表示步长，仍须优先选择真正更近的大 ID。
        const Candidate farther{1, {scale, 0, 0}, 0, base_slots, {}, true};
        const Candidate closer{2, {std::nextafter(scale, 0.0), 0, 0}, 0, base_slots, {}, true};
        check(selects_in_both_orders(scale, farther, closer, 2), __LINE__);
    }

    // 平方或坐标相减时，小分量可能被完全舍入。两种情况都要按原始输入区分。
    const Candidate outside[]{{1, {1, tiny, 0}, 0, base_slots, {}, true}};
    reject(plan_placement(valid, outside, {}), S::NoCandidate, __LINE__);
    const Candidate left{1, {-1, 0, 0}, 0, base_slots, {}, true};
    const Candidate right{2, {1, 0, 0}, 0, base_slots, {}, true};
    check(selects_in_both_orders(1, left, right, 2, {tiny, 0, 0}), __LINE__);
    check(selects_in_both_orders(2, left, right, 2, {tiny, 0, 0}), __LINE__);
    const Candidate shifted{1, {2, 0, 0}, 0, base_slots, {}, true};
    const Candidate origin{2, {}, 0, base_slots, {}, true};
    check(selects_in_both_orders(2, shifted, origin, 1, {1, 0, 0}), __LINE__);

    // 有限距离的平方可能溢出。超出可表示距离的点不能被选中。
    const auto max = std::numeric_limits<double>::max();
    request = {{0, 0, 0}, max, 0, 1, true};
    base[0].position = {max / 2, 0, 0};
    check(plan_placement(request, base, {}).status == S::Success, __LINE__);
    request.target[0] = -max;
    reject(plan_placement(request, base, {}), S::NoCandidate, __LINE__);
    return failures ? 1 : 0;
}
