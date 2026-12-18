#include <gametools/building/placement.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <vector>

using namespace gametools::building;
using Status = PlacementStatus;

// 独立参考模型。小整数坐标以精确平方距离比较，使用有序容器表达规则。
PlacementPlan reference(const PlacementRequest& request, std::span<const Candidate> candidates,
                        std::span<const SlotId> occupied) {
    std::map<std::pair<int, std::uint64_t>, PlacementPlan> eligible;
    Status fallback = Status::NoCandidate;
    const int radius = static_cast<int>(request.snap_radius);
    for (const Candidate& c : candidates) {
        if (request.orientation != c.orientation) continue;
        int distance = 0;
        for (int axis = 0; axis < 3; ++axis) {
            const int delta = static_cast<int>(c.position[axis] - request.target[axis]);
            distance += delta * delta;
        }
        if (distance > radius * radius) continue;
        fallback = Status::Unsupported;
        std::map<std::uint64_t, std::uint64_t> attachments;
        for (const auto& j : c.contacts) {
            if (j.supported && j.socket_type == j.required_type) attachments.emplace(j.id, j.node);
        }
        const bool anchored = request.can_anchor && c.ground_contact;
        if (!anchored && attachments.empty()) continue;
        PlacementPlan plan{Status::Success, c.id, c.position, c.orientation, anchored};
        const std::set<SlotId> slots(c.slots.begin(), c.slots.end());
        plan.slots.assign(slots.begin(), slots.end());
        for (auto [id, node] : attachments) plan.joints.push_back({id, node});
        eligible.emplace(std::make_pair(distance, c.id), std::move(plan));
    }
    if (eligible.empty()) return {fallback};
    const auto& best = eligible.begin()->second;
    for (const auto slot : best.slots) {
        if (std::find(occupied.begin(), occupied.end(), slot) != occupied.end())
            return {Status::Occupied};
    }
    return best;
}

int main() {
    unsigned cases = 0;
    unsigned calls = 0;
    std::map<Status, unsigned> totals;
    // 三个姿态分别距离目标 1、5、5 米，近点 ID 最大，两个远点按较小 ID 决胜。
    // 每个姿态独立取无接头、仅类型冲突、仅无支撑、混合多接头四种状态。
    for (unsigned types = 0; types < 64; ++types)
    for (unsigned ground = 0; ground < 8; ++ground)
    for (unsigned rotation = 0; rotation < 2; ++rotation)
    for (bool permission : {false, true})
    for (double radius : {0.0, 1.0, 5.0})
    for (unsigned orientation = 0; orientation < 3; ++orientation)
    for (unsigned conflict = 0; conflict < 4; ++conflict) {
        const PlacementRequest request{{2, -3, 4}, radius, orientation, 3, permission};
        std::array<std::vector<Contact>, 3> contacts;
        std::array<std::array<SlotId, 3>, 3> slots{};
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned k = 10 * (i + 1);
            slots[i] = {k + 2, k, k + 1};
            const Contact wrong{k + 5, 200, 7, 8, true};
            const Contact unsupported{k + 3, 201, 7, 7, false};
            switch ((types >> (2 * i)) & 3) {
            case 1: contacts[i] = {wrong}; break;
            case 2: contacts[i] = {unsupported}; break;
            case 3: contacts[i] = {{k + 9, 42, 1, 1, true}, wrong, {k + 1, 77, 8, 8, true},
                                    unsupported, {k + 6, 42, 2, 2, true}}; break;
            }
        }
        std::array<Candidate, 3> candidates{{
            {91, {2, -3, 3}, rotation, slots[0], contacts[0], (ground & 1) != 0},
            {40, {-1, 1, 4}, 0, slots[1], contacts[1], (ground & 2) != 0},
            {8, {2, -7, 7}, 0, slots[2], contacts[2], (ground & 4) != 0}
        }};
        std::array<SlotId, 3> occupied{303, 10 * conflict + 1, 101};
        const auto expected = reference(request, candidates, occupied);
        ++cases;
        ++totals[expected.status];
        for (int pass = 0; pass < 2; ++pass) {
            if (pass) {
                std::reverse(candidates.begin(), candidates.end());
                std::rotate(occupied.begin(), occupied.begin() + 1, occupied.end());
                for (auto& list : contacts) std::reverse(list.begin(), list.end());
                for (auto& list : slots) std::reverse(list.begin(), list.end());
            }
            const auto actual = plan_placement(request, candidates, occupied);
            ++calls;
            if (actual != expected) {
                std::cerr << "Mismatch types=" << types << " ground=" << ground << " rotation=" << rotation
                          << " permission=" << permission << " radius=" << radius
                          << " orientation=" << orientation << " conflict=" << conflict << " pass=" << pass
                          << " expected status/id=" << int(expected.status) << "/" << expected.candidate_id
                          << " actual=" << int(actual.status) << "/" << actual.candidate_id << '\n';
                return 1;
            }
        }
    }
    std::cout << "B1 oracle: " << cases << " cases, " << calls << " calls passed, success="
              << totals[Status::Success] << " no_candidate=" << totals[Status::NoCandidate]
              << " unsupported=" << totals[Status::Unsupported] << " occupied=" << totals[Status::Occupied] << '\n';
}
