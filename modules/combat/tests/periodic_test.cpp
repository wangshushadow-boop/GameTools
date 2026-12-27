#include <gametools/combat/periodic.hpp>

int main() {
    using namespace gametools::combat;

    // 同刻跳伤留到刷新后处理。分步与一次推进应有相同的总跳数和下一跳时刻。
    const auto early = ticks_before(0, 3000, 1000, 1000, 2000);
    if (early != TickBatch{true, 1000, 1, 2000}) return 1;
    const auto later = ticks_before(0, 4500, 1000, early.next_ms, 6000);
    if (later != TickBatch{true, 2000, 3, 5000}) return 2;
    const auto all = ticks_before(0, 4500, 1000, 1000, 6000);
    if (all != TickBatch{true, 1000, early.count + later.count, later.next_ms}) return 3;
    if (ticks_before(0, 3000, 1000, 1000, 4000) != TickBatch{true, 1000, 2, 3000}) return 4;

    constexpr TickBatch empty{true, 15, 0, 15};
    if (ticks_before(10, 20, 5, 15, 0) != empty || ticks_before(10, 20, 5, 15, 15) != empty ||
        ticks_before(10, 15, 5, 15, 20) != empty || ticks_before(10, 14, 5, 15, 20) != empty) return 5;
    if (ticks_before(10, 20, 5, 15, 16) != TickBatch{true, 15, 1, 20}) return 6;

    constexpr TickBatch rejected{false, 15, 0, 15};
    if (ticks_before(-1, 20, 5, 15, 20) != rejected || ticks_before(10, 10, 5, 15, 20) != rejected ||
        ticks_before(10, 9, 5, 15, 20) != rejected || ticks_before(10, 20, 0, 15, 0) != rejected ||
        ticks_before(10, 20, -1, 15, 20) != rejected || ticks_before(15, 20, 5, 15, 20) != rejected ||
        ticks_before(16, 20, 5, 15, 20) != rejected || ticks_before(10, 20, 5, 15, -1) != rejected) return 7;

    constexpr auto max = INT64_MAX;
    if (ticks_before(0, max, 1, 1, max) != TickBatch{true, 1, max - 1, max}) return 8;
    if (ticks_before(0, max, max, max, max) != TickBatch{true, max, 0, max}) return 9;
    // 即使首跳可执行，最后一跳再加间隔溢出时也拒绝整批。
    if (ticks_before(0, max, 3, max - 5, max) != TickBatch{false, max - 5, 0, max - 5}) return 10;
    return 0;
}
