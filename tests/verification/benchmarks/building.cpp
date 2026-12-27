#include "benchmark.hpp"
#include <gametools/building/batch.hpp>
#include <gametools/building/replacement.hpp>
#include <gametools/building/snap.hpp>
#include <gametools/building/stock.hpp>
#include <cstdio>
#include <numeric>

using namespace gametools::building;

namespace {
int time_plan(const char* name, auto run, auto check) {
    benchmark::Measurement m{};
    if (int error = benchmark::measure(m, run, check)) return error;
    std::printf("%s median_us=%.3f p95_us=%.3f new_calls=%zu temporary=%zu\n",
                name, m.median_us, m.p95_us, m.allocations, m.temporary);
    return 0;
}
} // namespace

int main() {
    std::printf("warmup=%d samples=%d\n", benchmark::warmup, benchmark::samples);
    // 左右端各对准一个支点，同一对支点应只产生一个姿态。
    const Socket offsets[]{{{100, 0}, {-1, 0, 0}, 0, -2}, {{100, 1}, {1, 0, 0}, 1, -2}};
    const OrientedTemplate shapes[]{{0, 0, offsets}};
    std::vector<Socket> nearby;
    for (std::uint64_t i = 0; i < 32; ++i) {
        const auto x = static_cast<std::int64_t>(4 * i);
        nearby.push_back({{2*i, 0}, {x-1, 0, 0}, 0, 2});
        nearby.push_back({{2*i+1, 0}, {x+1, 0, 0}, 1, 2});
    }
    const auto poses_ok = [](const PoseResult& result) {
        if (result.status != SocketStatus::Success || result.poses.size() != 32) return false;
        for (std::size_t i = 0; i < result.poses.size(); ++i) {
            const auto& pose = result.poses[i];
            if (pose.origin != GridPoint{static_cast<std::int64_t>(4*i), 0, 0} || pose.pairs.size() != 2 ||
                pose.pairs[0].b.instance != 2*i || pose.pairs[1].b.instance != 2*i+1) return false;
        }
        return true;
    };
    if (int error = time_plan("B2 nearby=64 poses=32", [&] { return generate_poses(shapes, nearby); }, poses_ok))
        return error;

    std::array<SlotId, 256> occupied{};
    std::iota(occupied.begin(), occupied.end(), SlotId{0});
    const SlotId old_slots[]{1, 2}, next_slots[]{2, 256};
    const Socket old[]{{{1, 0}, {}, 0, -2, SocketUse::Structural, 2, 2}};
    const Socket next[]{{{2, 0}, {}, 0, -2, SocketUse::Structural, 2}};
    const Socket supports[]{{{3, 0}, {}, 0, 2, SocketUse::Structural, 1, 1},
                            {{4, 0}, {}, 0, 2, SocketUse::Structural, 1, 1}};
    const IncidentJoint old_joints[]{{1, {1, 0}, {3, 0}}, {2, {1, 0}, {4, 0}}};
    const JointRemap mapping[]{{1, 3, {2, 0}}, {2, 4, {2, 0}}};
    const PartSnapshot current{{1, old_slots, old}, supports, old_joints};
    const auto replace = [&] { return plan_replacement(current, {2, next_slots, next}, mapping, occupied); };
    const auto replaced = [&](const PartChange& change) {
        return change.status == ChangeStatus::Success && change.released == std::vector<SlotId>{1} &&
               change.added == std::vector<SlotId>{256} && std::ranges::equal(change.preserved, mapping) &&
               change.added_joints == std::vector<IncidentJoint>{{3, {2, 0}, {3, 0}}, {4, {2, 0}, {4, 0}}};
    };
    if (int error = time_plan("B3 occupied=256 joints=2", replace, replaced)) return error;

    // 连铺 32 段墙，只有首段锚定。结构能否承重由独立求解判定。
    std::vector<BatchPart> parts;
    std::vector<BatchJoint> joints;
    constexpr auto local = EndpointSpace::Local;
    for (std::uint64_t i = 0; i < 32; ++i) {
        const auto x = static_cast<std::int64_t>(i);
        parts.push_back({i, {256+i}, {{{i, 0}, {x, 0, 0}, 0, -1}, {{i, 1}, {x+1, 0, 0}, 0, 1}}, i == 0});
        if (i) joints.push_back({i, {local, {i-1, 1}}, {local, {i, 0}}});
    }
    const auto batch = [&] { return plan_batch(parts, joints, {}, occupied); };
    const auto ready = [&](const BatchPlan& plan) {
        return plan.status == BatchStatus::Success && plan.parts == parts && plan.joints == joints;
    };
    if (int error = time_plan("B4 occupied=256 parts=32 joints=31", batch, ready)) return error;

    constexpr std::int32_t lengths[]{1, 5, 10, 20}, counts[]{10, 4, 2, 1};
    std::array<std::int32_t, 4> used{};
    const auto span = [&] {
        int matches = 0;
        for (int i = 0; i < 128; ++i)
            if (plan_stock_span({lengths, counts}, {0, 30}, 8, used) && used[2] == 1 && used[3] == 1)
                ++matches;
        return matches;
    };
    return time_plan("stock calls=128", span, [](int n) { return n == 128; });
}
