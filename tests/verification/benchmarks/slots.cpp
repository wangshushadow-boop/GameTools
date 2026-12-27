#include "benchmark.hpp"
#include <gametools/inventory/slots.hpp>
#include <cstdio>

int main() {
    using namespace gametools::inventory;
    // 满包中交替用一种材料换另一种。其余六种各保留多个拆开的堆。
    std::array<Slot, 35> bag{};
    for (std::uint32_t i = 0; i < 34; ++i) bag[i] = {i % 6, 1, i + 1};
    bag.back() = {6, 1};
    Slot targets[]{{0, 6}, {1, 6}, {2, 6}, {3, 6}, {4, 5}, {5, 5}, {6}, {7, 1}};
    constexpr int calls = 128;
    const auto run = [&] {
        for (int i = 0; i < calls; ++i) {
            if (reconcile_slots(bag, targets) != SlotStatus::Success || bag.back().item != 7u - i % 2)
                return false;
            std::swap(targets[6].count, targets[7].count);
        }
        return true;
    };
    benchmark::Measurement m{};
    if (int error = benchmark::measure(m, run, [](bool ok) { return ok; })) return error;
    std::printf("slots=35 targets=8 median_ns=%.2f p95_ns=%.2f new_calls=%zu\n",
                m.median_us * 1000 / calls, m.p95_us * 1000 / calls, m.allocations);
}
