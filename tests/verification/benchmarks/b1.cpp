#include "benchmark.hpp"
#include <gametools/building/placement.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numeric>

int main() {
    using namespace gametools::building;
    constexpr std::size_t side = 16;
    constexpr std::size_t count = side * side;
    constexpr std::size_t selected = 11 * side + 9;
    // 目标最靠近 (9,11) 处的候选。四个接触中，只有前两个匹配且有支撑。
    const PlacementRequest request{{2.28, 0, 2.72}, 4.0, 0, 4, false};
    std::array<std::array<SlotId, 4>, count> slots{};
    std::array<std::array<Contact, 4>, count> contacts{};
    std::array<Candidate, count> candidates{};
    for (std::size_t i = 0; i < count; ++i) {
        const auto x = i % side;
        const auto z = i / side;
        for (std::size_t j = 0; j < 4; ++j) {
            const std::uint64_t id = 4 * i + j + 1;
            slots[i][j] = 10000 + id;
            contacts[i][j] = Contact{id, 20000 + id, 1, j == 2 ? 2u : 1u, j != 3};
        }
        candidates[i] = Candidate{i + 1, {x * 0.25, 0, z * 0.25},
                                  static_cast<std::uint32_t>((x + z) % 4),
                                  slots[i], contacts[i], false};
    }
    std::array<SlotId, 1024> occupied{};
    std::iota(occupied.begin(), occupied.end(), SlotId{1});
    std::printf("candidates=%zu orientations=4 slots=4 contacts=4 occupied=%zu warmup=%d samples=%d\n",
                candidates.size(), occupied.size(), benchmark::warmup, benchmark::samples);
    for (const bool conflict : {false, true}) {
        // 仅改变占位快照最后一项。当前候选第四个槽位冲突时，不能改选别的候选。
        if (conflict) occupied.back() = slots[selected].back();
        const auto run = [&] { return plan_placement(request, candidates, occupied); };
        const auto correct = [&](const auto& plan) {
            if (conflict) return plan.status == PlacementStatus::Occupied &&
                                 plan.slots.empty() && plan.joints.empty();
            return plan.status == PlacementStatus::Success &&
                   plan.candidate_id == selected + 1 && plan.joints.size() == 2 &&
                   std::ranges::equal(plan.slots, slots[selected]);
        };
        benchmark::Measurement m{};
        if (int error = benchmark::measure(m, run, correct)) return error;
        std::printf("preview=%s median_us=%.3f p95_us=%.3f new_calls=%zu temporary=%zu\n",
                    conflict ? "occupied" : "success", m.median_us, m.p95_us, m.allocations, m.temporary);
    }

    // 压力场景。64 个同朝向候选全部落在球面，验证精确比较和按 ID 决胜的成本。
    const PlacementRequest boundary{{}, 15.0, 0, 4, false};
    for (auto& candidate : candidates)
        candidate.position = candidate.id % 2 ? LocalPoint{2, 10, 11} : LocalPoint{15, 0, 0};
    const auto run = [&] { return plan_placement(boundary, candidates, occupied); };
    const auto correct = [](const auto& plan) {
        return plan.status == PlacementStatus::Success && plan.candidate_id == 1;
    };
    benchmark::Measurement m{};
    if (int error = benchmark::measure(m, run, correct)) return error;
    std::printf("preview=boundary median_us=%.3f p95_us=%.3f new_calls=%zu temporary=%zu\n",
                m.median_us, m.p95_us, m.allocations, m.temporary);
}
