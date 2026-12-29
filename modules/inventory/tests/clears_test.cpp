#include <gametools/inventory/slots.hpp>
#include <array>
#include <bit>
#include <limits>

namespace {
using namespace gametools::inventory;
using Bag = std::array<Slot, 4>;

// 小容器穷举每个可移走的子集，独立核对保留量和新堆需要的格数。
std::optional<std::size_t> enumerate(std::span<const Slot> bag, std::span<const Incoming> incoming) {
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

// 两格容器独立尝试下一步入库或移走任意一堆。每一步都需满足剩余预算。
using Pair = std::array<Slot, 2>;
using Batch = std::array<Incoming, 2>;
bool reachable(Pair bag, Batch items, std::span<const Incoming> delivery, std::size_t left) {
    if (!items[0].count) std::swap(items[0], items[1]);
    if (!items[0].count) {
        const auto cost = enumerate(bag, delivery);
        return cost && *cost <= left;
    }
    const auto batch = std::span(items).first(items[1].count ? 2 : 1);
    const auto cost = required_writes(bag, batch, delivery);
    if (!cost || *cost > left || left < std::size_t(items[0].count + items[1].count)) return false;
    for (std::size_t i = 0; i < bag.size(); ++i) {
        if (!bag[i].count) continue;
        auto cleared = bag;
        cleared[i] = {};
        if (reachable(cleared, items, delivery, left - 1)) return true;
    }
    for (std::size_t index = 0; index < batch.size(); ++index) {
        const auto item = batch[index];
        int held = 0;
        auto target = bag.size();
        for (std::size_t i = 0; i < bag.size(); ++i) {
            if (!bag[i].count || bag[i].item != item.item) continue;
            held += bag[i].count;
            if (target == bag.size()) target = i;
        }
        if (target == bag.size()) target = !bag[0].count ? 0 : 1;
        if (held >= item.limit || (!held && bag[target].count)) continue;
        auto next = bag;
        next[target] = {item.item, bag[target].count + 1};
        auto remaining = items;
        --remaining[index].count;
        if (reachable(next, remaining, delivery, left - 1)) return true;
    }
    return false;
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

    if (required_writes(bag, {}, std::array{Incoming{0, 8, 14}}) != 1 ||
        required_writes(Pair{Slot{0, 1}, Slot{0, 1}}, std::array{Incoming{0, 8, 5}}, {}) != 10 ||
        required_writes(Pair{}, std::array{Incoming{0, 5, 3}}, std::array{Incoming{0, 3, 3}}) != 7 ||
        required_writes(Pair{}, std::array{Incoming{id, max, 1}}, std::array{Incoming{id, 1, 1}}) != 2 * std::size_t(max) ||
        required_writes(Pair{}, std::array{Incoming{id, max, max}}, std::array{Incoming{id, max, max}}) != std::size_t(max) + 1)
        return 6;
    if (required_writes({}, std::array{Incoming{0, 1, 2}}, {}) || required_writes(bag, std::array{Incoming{0, -1, 1}}, {}) ||
        required_writes(bag, std::array{Incoming{0, 1, 0}}, {}) || required_writes(bag, std::array{Incoming{7, 1, 2}}, {}) ||
        required_writes(bag, std::array{Incoming{0, 1, 3}}, std::array{Incoming{0, 1, 1}}) ||
        required_writes(bag, std::array{Incoming{0, 1, 3}}, std::array{Incoming{0, 1, 3}, Incoming{0, 1, 3}}) ||
        bag != before) return 7;
    for (auto a : choices) for (auto b : choices) for (int limit = 1; limit <= 4; ++limit)
        for (int count = 1; count <= 7; ++count) for (int final = 0; final <= limit; ++final) {
            const Pair state{a, b};
            const Incoming item{0, count, limit};
            const std::array delivery{final ? Incoming{0, final, limit} : Incoming{2, 1, 2}, Incoming{1, 2, 3}};
            const auto budget = required_writes(state, {&item, 1}, delivery);
            if (!budget || !reachable(state, {item}, delivery, *budget)) return 8;
        }
    constexpr std::array units{Incoming{0, 3, 2}, Incoming{1, 1, 3}};
    if (required_writes(Pair{}, units, {}) != 5 ||
        required_writes(Pair{}, units, std::array{Incoming{0, 2, 2}, Incoming{1, 3, 3}}) != 7 ||
        required_writes(Pair{}, units, std::array{Incoming{2, 1, 1}, Incoming{3, 1, 1}}) != 7 ||
        required_writes(std::array{Slot{}}, units, {}) != 6 ||
        required_writes(bag, std::array{units[0], units[0]}, {}) ||
        required_writes(bag, units, std::array{Incoming{1, 1, 1}}) ||
        required_writes(bag, std::array{Incoming{0, 0, 1}}, {})) return 9;
    for (auto a : choices) for (auto b : choices) for (int x = 1; x <= 3; ++x)
        for (int y = 1; y <= 3; ++y) for (unsigned mask = 0; mask < 4; ++mask) {
            const Pair state{a, b};
            const Batch items{Incoming{0, x, 2}, Incoming{1, y, 3}};
            const Batch delivery{mask & 1 ? Incoming{0, 2, 2} : Incoming{2, 1, 1},
                mask & 2 ? Incoming{1, 2, 3} : Incoming{3, 1, 1}};
            const auto budget = required_writes(state, items, delivery);
            if (!budget || !reachable(state, items, delivery, *budget)) return 10;
        }
    return 0;
}
