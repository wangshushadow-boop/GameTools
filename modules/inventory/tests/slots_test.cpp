#include <gametools/inventory/slots.hpp>
#include <array>
#include <limits>

int main() {
    using namespace gametools::inventory;
    using S = SlotStatus;
    constexpr auto max = std::numeric_limits<std::int32_t>::max();
    constexpr Slot tool{7, 1, 0, false};
    constexpr Slot pack{9, 1, 27, false};

    // 编号零是合法物品。拆堆留空实例，合堆保留目标，整堆交换携带原实例。
    Slot a{0, 5, 11}, b{};
    if (move_slot(a, b, 2) != S::Success || a != Slot{0, 3, 11} || b != Slot{0, 2}) return 1;
    b.instance = 12;
    if (move_slot(b, a, 2) != S::Success || a != Slot{0, 5, 11} || b != Slot{}) return 2;
    if (move_slot(a, b, 5) != S::Success || b != Slot{0, 5, 11} || a != Slot{}) return 3;
    a = tool;
    if (move_slot(b, a, 1) != S::NoCapacity || move_slot(b, b, 1) != S::InvalidInput ||
        move_slot(b, a, 0) != S::InvalidInput || move_slot(b, a, 6) != S::InvalidInput ||
        a != tool || b != Slot{0, 5, 11}) return 4;
    if (move_slot(b, a, 5) != S::Success || a != Slot{0, 5, 11} || b != tool) return 5;
    b = {0, max, 12};
    if (move_slot(a, b, 1) != S::Overflow || a != Slot{0, 5, 11} || b != Slot{0, max, 12}) return 6;

    // 满格时不擅自合堆。先列新增物品，后列可腾格的扣料也能整笔放下。
    using Bag = std::array<Slot, 5>;
    Bag bag{Slot{0, 3, 11}, tool, Slot{0, 2, 12}, Slot{1, 1, 13}, Slot{2, 1, 14}};
    const auto full = bag;
    if (reconcile_slots(bag, std::array{Slot{0, 4}, pack}) != S::NoCapacity || bag != full) return 7;
    if (reconcile_slots(bag, std::array{Slot{0, -1}}) != S::InvalidInput ||
        reconcile_slots(bag, std::array{Slot{0, 0}, Slot{0, 1}}) != S::InvalidInput ||
        reconcile_slots(bag, std::array{tool}) != S::InvalidInput || bag != full) return 8;
    const std::array recipe{Slot{4, 6, 26}, pack, Slot{0, 4}, Slot{1, 0}, Slot{2, 0}};
    if (reconcile_slots(bag, recipe) != S::Success ||
        bag != Bag{full[0], tool, Slot{0, 1, 12}, recipe[0], pack}) return 9;
    if (reconcile_slots(bag, std::array{Slot{0, max}}) != S::Success ||
        bag[0] != Slot{0, max - 1, 11} || bag[2] != Slot{0, 1, 12}) return 10;
    if (sort_slots(bag) != S::Success || bag != Bag{Slot{0, max, 11}, recipe[0], tool, pack, {}}) return 11;

    const Bag overflow{tool, Slot{0, max, 11}, Slot{0, 1, 12}};
    bag = overflow;
    if (sort_slots(bag) != S::Overflow || bag != overflow) return 12;
    const Bag mixed{tool, {}, Slot{0, 3, 11}, Slot{7, 1, 15, false}, Slot{0, 2, 12}};
    bag = mixed;
    if (shrink_slots(bag, 3) != S::NoCapacity || shrink_slots(bag, 6) != S::InvalidInput ||
        bag != mixed) return 13;
    if (shrink_slots(bag, 4) != S::Success || bag != Bag{tool, mixed[4], mixed[2], mixed[3], {}}) return 14;
    if (sort_slots(bag) != S::Success || bag != Bag{Slot{0, 5, 12}, tool, mixed[3]}) return 15;
    if (shrink_slots({}, 0) != S::Success || sort_slots({}) != S::Success ||
        reconcile_slots({}, {}) != S::Success || reconcile_slots({}, std::array{pack}) != S::NoCapacity) return 16;

    // 只改旧堆时保留拆分位置。新增物品夹在旧目标之间时，按目标顺序填入腾出的空格。
    bag = full;
    if (reconcile_slots(bag, std::array{Slot{0, 7}, Slot{1, 0}, Slot{3, 0}}) != S::Success ||
        bag != Bag{Slot{0, 5, 11}, tool, full[2], {}, full[4]}) return 17;
    if (reconcile_slots(bag, std::array{Slot{0, 3}, pack, Slot{2, 2}}) != S::Success ||
        bag != Bag{full[0], tool, pack, {}, Slot{2, 2, 14}}) return 18;

    // 从即将失效的末格换装，旧装备与末格材料都必须能放下。
    constexpr Slot large{10, 1, 28, false};
    Slot worn = large;
    const Bag packed{tool, {}, full[2], full[3], pack};
    bag = packed;
    if (exchange_equipped(bag, worn, 4, 5, 3) != S::NoCapacity || bag != packed || worn != large) return 19;
    bag[0] = {};
    if (exchange_equipped(bag, worn, 4, 5, 3) != S::Success ||
        bag != Bag{full[3], large, full[2]} || worn != pack) return 20;
    if (exchange_equipped(bag, worn, 1, 3, 5) != S::Success || worn != large || bag[1] != pack) return 21;
    const auto before = bag;
    if (exchange_equipped(bag, worn, 3, 5, 3) != S::NoCapacity || worn != large || bag != before) return 22;
    if (exchange_equipped(bag, worn, 4, 5, 4) != S::Success || worn != Slot{} || bag[3] != large) return 23;
    if (exchange_equipped(bag, worn, 1, 4, 4) != S::Success || worn != pack || bag[1] != Slot{}) return 24;
    const auto stable = bag;
    if (exchange_equipped(bag, worn, 0, 4, 4) != S::InvalidInput ||
        exchange_equipped(bag, worn, 4, 4, 5) != S::InvalidInput ||
        exchange_equipped(bag, worn, 1, 3, 4) != S::InvalidInput ||
        exchange_equipped(bag, worn, 1, 6, 4) != S::InvalidInput ||
        exchange_equipped(bag, worn, 1, 4, 6) != S::InvalidInput ||
        exchange_equipped(bag, bag[3], 1, 4, 5) != S::InvalidInput ||
        bag != stable || worn != pack) return 25;
    worn = {};
    if (exchange_equipped(bag, worn, 1, 4, 4) != S::InvalidInput || bag != stable || worn != Slot{}) return 26;
    return 0;
}
