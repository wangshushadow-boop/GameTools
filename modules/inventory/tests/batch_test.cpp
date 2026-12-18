#include <gametools/inventory/batch.hpp>
#include <array>
#include <limits>

int main() {
    using namespace gametools::inventory;
    using Slots = std::array<std::int32_t, 3>;
    constexpr auto max = std::numeric_limits<std::int32_t>::max();
    constexpr auto min = std::numeric_limits<std::int32_t>::min();
    const Slots limits{10, 30, max};
    Slots counts{5, 9, 0};
    if (apply_batch(counts, Slots{-5, 21, max}, limits) != BatchStatus::Success ||
        counts != Slots{0, 30, max}) return 1;
    const auto before = counts;
    if (apply_batch(counts, Slots{1, -3, 1}, limits) != BatchStatus::NoCapacity || counts != before) return 2;
    if (apply_batch(counts, Slots{1, -3, min}, limits) != BatchStatus::InsufficientSource || counts != before) return 3;
    if (apply_batch(counts, {}, limits) != BatchStatus::InvalidInput || counts != before) return 4;
    if (apply_batch(counts, Slots{1, 0, 0}, Slots{5, 29, max}) != BatchStatus::InvalidInput || counts != before) return 5;
    if (apply_batch(counts, Slots{}, limits) != BatchStatus::Success || counts != before) return 6;
    if (apply_batch({}, {}, {}) != BatchStatus::Success) return 7;
    counts = {-1, 0, 0};
    if (apply_batch(counts, Slots{}, limits) != BatchStatus::InvalidInput || counts[0] != -1) return 8;
    return 0;
}
