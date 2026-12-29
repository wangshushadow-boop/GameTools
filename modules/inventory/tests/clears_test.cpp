#include <gametools/inventory/slots.hpp>
#include <array>
#include <bit>
#include <limits>

namespace {
using namespace gametools::inventory;
using Bag = std::array<Slot, 4>;

// 小容器穷举每个可移走的子集，独立核对保留量和新堆需要的格数。
std::optional<std::size_t> enumerate(const Bag& bag, std::span<const Incoming> incoming) {
    std::optional<std::size_t> best;
    for (unsigned mask = 0; mask < (1u << bag.size()); ++mask) {
        const auto steps = std::size_t(std::popcount(mask));
        if (best && steps >= *best) continue;
        std::size_t free = 0;
        for (std::size_t i = 0; i < bag.size(); ++i)
            if (!bag[i].count || (mask & (1u << i))) ++free;
        bool fits = true;
        for (const auto& item : incoming) {
            std::int64_t held = 0;
            for (std::size_t i = 0; i < bag.size(); ++i)
                if (!(mask & (1u << i)) && bag[i].item == item.item) held += bag[i].count;
            if (held + item.count > item.limit || (!held && !free)) {
                fits = false;
                break;
            }
            if (!held) --free;
        }
        if (fits) best = steps;
    }
    return best;
}
} // namespace

int main() {
    using namespace gametools::inventory;
    if (minimum_clears({}, {}) != 0 || minimum_clears({}, std::array{Incoming{0, 1, 1}})) return 1;

    // 优先移走大堆，腾出的格可同时容纳新品。旧物必须清空时须为它另留一格。
    constexpr Slot tool{7, 1, 23, false};
    Bag bag{Slot{0, 3}, Slot{0, 8}, Slot{0, 3}, tool};
    const auto before = bag;
    if (minimum_clears(bag, std::array{Incoming{0, 1, 15}}) != 0 ||
        minimum_clears(bag, std::array{Incoming{0, 8, 14}, Incoming{1, 2, 2}}) != 1 ||
        minimum_clears(bag, std::array{Incoming{0, 9, 14}, Incoming{1, 2, 2}}) != 2 ||
        minimum_clears(bag, std::array{Incoming{0, 1, 1}, Incoming{1, 1, 1},
            Incoming{2, 1, 1}, Incoming{3, 1, 1}}) != 4 || bag != before) return 2;
    if (minimum_clears(bag, std::array{Incoming{0, 1, 1}, Incoming{0, 2, 2}}) ||
        minimum_clears(bag, std::array{Incoming{0, 0, 1}}) ||
        minimum_clears(bag, std::array{Incoming{0, -1, 1}}) ||
        minimum_clears(bag, std::array{Incoming{0, 3, 2}}) ||
        minimum_clears(bag, std::array{Incoming{7, 1, 1}}) ||
        minimum_clears(std::array{Slot{1, -1}}, {}) ||
        minimum_clears(std::array{Slot{0, 2, 9, false}}, {}) || bag != before) return 3;
    constexpr auto max = std::numeric_limits<std::int32_t>::max();
    constexpr auto id = std::numeric_limits<std::uint32_t>::max();
    if (minimum_clears(std::array{Slot{id, max}, Slot{id, max}, Slot{id, 1}},
            std::array{Incoming{id, max - 1, max}}) != 2) return 4;

    constexpr std::array choices{Slot{}, Slot{0, 1}, Slot{0, 2}, Slot{0, 3}, Slot{1, 1}, Slot{1, 3}, tool};
    for (const auto a : choices) for (const auto b : choices)
        for (const auto c : choices) for (const auto d : choices) {
            const Bag state{a, b, c, d};
            for (int x = 1; x <= 5; ++x) for (int y = 1; y <= 5; ++y) {
                const std::array incoming{Incoming{0, 1, x}, Incoming{1, 1, y}, Incoming{2, 1, 1}};
                if (minimum_clears(state, incoming) != enumerate(state, incoming)) return 5;
            }
        }
    return 0;
}
