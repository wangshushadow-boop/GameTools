#include <gametools/combat/periodic.hpp>
#include <algorithm>

namespace gametools::combat {

TickBatch ticks_before(std::int64_t start_ms, std::int64_t end_ms, std::int64_t interval_ms,
                       std::int64_t next_ms, std::int64_t before_ms) noexcept {
    const TickBatch rejected{false, next_ms, 0, next_ms};
    if (start_ms < 0 || end_ms <= start_ms || interval_ms <= 0 || next_ms <= start_ms || before_ms < 0)
        return rejected;

    const auto limit = std::min(end_ms, before_ms);
    if (next_ms >= limit) return {true, next_ms, 0, next_ms};

    // 先定位严格早于上界的最后一跳，乘积至多为 limit - 1 - next_ms。
    const auto steps = (limit - 1 - next_ms) / interval_ms;
    const auto last = next_ms + steps * interval_ms;
    if (last > INT64_MAX - interval_ms) return rejected;
    return {true, next_ms, steps + 1, last + interval_ms};
}

} // namespace gametools::combat
