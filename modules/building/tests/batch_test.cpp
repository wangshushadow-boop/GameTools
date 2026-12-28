#include <gametools/building/batch.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "batch_test.cpp:%d\n", line); ++failures; }
    };
    using Status = BatchStatus;
    constexpr auto local = EndpointSpace::Local, world = EndpointSpace::World;
    constexpr auto max_id = std::numeric_limits<std::uint64_t>::max();
    // 世界与蓝图中都有键 (0,0)。墙与地基通过两个接头并联。
    std::array<BatchPart, 2> parts{{
        {1, {21, 20}, {{{1, 1}, {}, 1, -2}, {{1, 0}, {}, 1, -2}}},
        {0, {10}, {{{0, 2}, {}, 1, 2}, {{0, 0}, {}, 2, -1}, {{0, 1}, {}, 1, 2}}, true}
    }};
    std::array<BatchJoint, 3> joints{{
        {max_id, {world, {0, 0}}, {local, {0, 0}}},
        {1, {local, {1, 0}}, {local, {0, 1}}},
        {0, {local, {1, 1}}, {local, {0, 2}}}
    }};
    std::array<Socket, 1> nearby{{{{0, 0}, {}, 2, 1, SocketUse::Structural, 2, 1}}};
    const SlotId occupied[]{30};
    const auto initial = plan_batch(parts, joints, nearby, occupied);
    check(initial.status == Status::Success && initial.parts.size() == 2 &&
          initial.parts[0].anchored && initial.parts[1].slots == std::vector<SlotId>{20, 21} &&
          initial.parts[0].sockets.front().key.number == 0 && initial.parts[0].sockets.front().used == 0 &&
          initial.joints.size() == 3 && initial.joints[0].id == 0 && initial.joints.back().b.space == world, __LINE__);
    std::ranges::reverse(parts);
    std::ranges::reverse(joints);
    for (auto& joint : joints) std::swap(joint.a, joint.b);
    check(plan_batch(parts, joints, nearby, occupied) == initial, __LINE__);
    check(plan_batch({}, {}, {}, {}) == BatchPlan{Status::Success}, __LINE__);

    const auto reject = [&](auto p, auto j, Status status, int line) {
        const auto p0 = p;
        const auto j0 = j;
        const auto world0 = nearby;
        check(plan_batch(p, j, nearby, occupied) == BatchPlan{status} &&
              p == p0 && j == j0 && nearby == world0, line);
    };
    auto bad = parts;
    bad.back().slots.push_back(30);
    reject(bad, joints, Status::Occupied, __LINE__);
    bad.back().slots.back() = 10;
    reject(bad, joints, Status::Occupied, __LINE__);
    bad.back().slots.back() = 20;
    reject(bad, joints, Status::InvalidInput, __LINE__);
    bad = parts;
    bad.back().sockets.front().direction = 2;
    reject(bad, joints, Status::Incompatible, __LINE__);
    auto pair = joints;
    pair[0].a = pair[1].a;
    reject(parts, pair, Status::Capacity, __LINE__);
    pair[0].b = pair[1].b;
    std::swap(pair[0].a, pair[0].b);
    reject(parts, pair, Status::InvalidInput, __LINE__);
    pair = joints;
    pair.back().b.key.number = 9;
    reject(parts, pair, Status::MissingReference, __LINE__);
    pair[0].id = pair[1].id;
    reject(parts, pair, Status::InvalidInput, __LINE__);

    // 两个新件争用同一个世界端点，恰好满额时可放。
    bad = parts;
    bad[1].sockets.push_back({{1, 2}, {}, 2, -1});
    std::vector<BatchJoint> shared(joints.begin(), joints.end());
    shared.push_back({10, {local, {1, 2}}, {world, {0, 0}}});
    reject(bad, shared, Status::Capacity, __LINE__);
    nearby[0].used = 0;
    check(plan_batch(bad, shared, nearby, occupied).status == Status::Success, __LINE__);
    // 最后一条边位置不符且世界端点已满，先拒绝位置。
    nearby[0].used = nearby[0].capacity;
    nearby[0].position[0] = 1;
    reject(parts, joints, Status::Incompatible, __LINE__);
    return failures != 0;
}
