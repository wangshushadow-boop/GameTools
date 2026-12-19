#include <gametools/equipment/loadout.hpp>
#include <array>

int main() {
    using namespace gametools::equipment;
    constexpr auto high = std::uint64_t{1} << 63;
    constexpr auto equip = Action::Equip, unequip = Action::Unequip;
    constexpr std::array initial{Item{20, 1}, Item{10, 2, 1}, Item{30, 4, 2}};
    auto items = initial;
    constexpr std::array<std::uint64_t, 3> sentinels{44, 55, 66};
    auto out = sentinels;
    auto result = plan_change(items, 7, {equip, {40, 3}}, out);
    if (result.status != Status::Success || result.count != 2 || result.occupied_after != 7 ||
        out[0] != 20 || out[1] != 10 || out[2] != 66 || items != initial) return 1;
    result = plan_change(items, 15, {equip, {40, 8, 3}}, out);
    if (result.status != Status::Success || result.count != 2 || result.occupied_after != 9 ||
        out[0] != 10 || out[1] != 30 || items != initial) return 2;
    result = plan_change(items, 7, {unequip, {10, 0}}, out);
    if (result.status != Status::Success || result.count != 1 || out[0] != 10 || result.occupied_after != 5) return 3;
    const Item large[]{{40, 3, 1}};
    result = plan_change(large, 3, {equip, {10, 2, 1}}, out);
    if (result.status != Status::Success || result.count != 1 || out[0] != 40 || result.occupied_after != 2) return 4;
    result = plan_change({}, high, {equip, {1, high}}, {});
    if (result.status != Status::Success || result.count || result.occupied_after != high) return 5;

    out = sentinels;
    result = plan_change(items, 7, {equip, {40, 3}}, std::span(out).first(1));
    if (result.status != Status::BufferTooSmall || result.count != 2 || out != sentinels) return 6;
    if (plan_change(items, 7, {equip, items[0]}, out).status != Status::Unchanged ||
        plan_change(items, 7, {unequip, {99, 0}}, out).status != Status::NotEquipped ||
        out != sentinels || items != initial) return 7;

    const auto rejects = [&](Request request) {
        const auto before = items;
        return plan_change(items, 7, request, out).status == Status::InvalidInput && out == sentinels && items == before;
    };
    if (!rejects({equip, {20, 2}}) || !rejects({equip, {1, 0}}) || !rejects({equip, {0, 4}}) ||
        !rejects({equip, {1, 8}}) || !rejects({unequip, {0, 0}}) ||
        !rejects({static_cast<Action>(2), {1, 1}})) return 8;
    for (const auto bad : {Item{20, 4}, Item{3, 2}, Item{3, 4, 1}, Item{3, 8}, Item{0, 4}, Item{3, 0}}) {
        items[2] = bad;
        if (!rejects({equip, items[0]})) return 9;
    }
    std::array<Item, 64> full{};
    std::array<std::uint64_t, 64> removed{};
    for (std::size_t i = 0; i < full.size(); ++i) full[i] = {i + 1, std::uint64_t{1} << i};
    result = plan_change(full, UINT64_MAX, {equip, {65, UINT64_MAX}}, removed);
    if (result.status != Status::Success || result.count != 64 || result.occupied_after != UINT64_MAX) return 10;
    for (std::size_t i = 0; i < full.size(); ++i) if (removed[i] != i + 1) return 11;
    return 0;
}
