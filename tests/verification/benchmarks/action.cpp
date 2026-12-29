#include "benchmark.hpp"
#include <gametools/action/action.hpp>
#include <gametools/action/interaction.hpp>
#include <array>
#include <cstdio>

int main() {
    using namespace gametools::action;
    constexpr Spec base{1, 0, 10, 400, 1, 0, 4};
    constexpr Spec next{2, 0, 11, 200, 4, 0, 0, 2};
    constexpr Window windows[]{{100, 200, 1}, {125, 250, 2}};
    constexpr int calls = 128;
    std::printf("warmup=%d samples=%d calls_per_sample=%d\n", benchmark::warmup, benchmark::samples, calls);
    for (const std::size_t count : {1u, 2u, 8u, 64u}) {
        std::array<Slot, 64> storage{};
        auto slots = std::span{storage}.first(count);
        for (std::uint32_t i = 1; i < count; ++i) {
            if (exclude(slots, 0, i) != Status::Success) return 1;
        }
        if (!start(slots, base, 1).accepted() || advance(slots, 0, 125) != Status::Advanced) return 2;
        const auto run = [&] {
            int accepted = 0;
            for (int i = 0; i < calls; ++i) {
                if (decide(slots, next, 1, windows).status == Status::Interrupted) ++accepted;
            }
            return accepted;
        };
        benchmark::Measurement m{};
        if (benchmark::measure(m, run, [](int hits) { return hits == calls; })) return 3;
        std::printf("action.decide groups=%zu median_ns=%.2f p95_ns=%.2f new_calls=%zu\n",
                    count, m.median_us * 1000 / calls, m.p95_us * 1000 / calls, m.allocations);
    }

    // 每个循环都经过缓存、打断、完成和快照恢复。固定校验和防止编译器丢弃结果。
    std::array<Slot, 2> slots{}, saved{};
    if (exclude(slots, 0, 1) != Status::Success || capture(slots, saved) != Status::Success) return 4;
    const auto cycle = [&] {
        int checksum = 0;
        for (int i = 0; i < calls; ++i) {
            if (!start(slots, base, 1).accepted() ||
                advance(slots, 0, 150) != Status::Advanced ||
                offer(slots, 1, {3, 1, 500}, 150) != Status::Success ||
                start(slots, next, 1, windows).status != Status::Interrupted ||
                advance(slots, 0, 200) != Status::Completed ||
                finish(slots, 0) != Status::Success) return -1;
            checksum += static_cast<int>(take(slots, 1, 350).input.id);
            if (restore(slots, saved) != Status::Success) return -1;
        }
        return checksum;
    };
    benchmark::Measurement m{};
    if (benchmark::measure(m, cycle, [](int sum) { return sum == 3 * calls; })) return 5;
    std::printf("action.cycle groups=2 median_ns=%.2f p95_ns=%.2f new_calls=%zu checksum=%d\n",
                m.median_us * 1000 / calls, m.p95_us * 1000 / calls, m.allocations, 3 * calls);

    // 按距离递减检查候选。最近一项不可用，最终应保留次近项。
    const auto scan = [] {
        std::optional<InteractionRank> best;
        for (int i = calls; i > 0; --i) {
            const InteractionRank candidate{i % 2 == 0, double(i * i)};
            if (prefer_interaction(candidate, best)) best = candidate;
        }
        return best;
    };
    if (benchmark::measure(m, scan, [](auto best) { return best && best->available && best->distance_squared == 4; })) return 6;
    std::printf("action.interaction candidates=%d median_us=%.3f p95_us=%.3f new_calls=%zu\n",
                calls, m.median_us, m.p95_us, m.allocations);
    return 0;
}
