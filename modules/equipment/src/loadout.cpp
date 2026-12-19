#include <gametools/equipment/loadout.hpp>

namespace gametools::equipment {

Result plan_change(std::span<const Item> equipped, std::uint64_t allowed_slots,
                   Request request, std::span<std::uint64_t> removed_ids) noexcept {
    const auto valid = [allowed_slots](Item item) {
        return item.instance && item.slots && !(item.slots & ~allowed_slots);
    };
    const bool equip = request.action == Action::Equip;
    if (equipped.size() > 64 || !request.item.instance ||
        (!equip && request.action != Action::Unequip) || (equip && !valid(request.item))) {
        return {Status::InvalidInput};
    }

    std::uint64_t occupied = 0, groups = 0;
    bool unchanged = false;
    for (std::size_t i = 0; i < equipped.size(); ++i) {
        const Item item = equipped[i];
        if (!valid(item) || (occupied & item.slots) || (groups & item.groups)) return {Status::InvalidInput};
        for (const Item previous : equipped.first(i)) {
            if (previous.instance == item.instance) return {Status::InvalidInput};
        }
        if (equip && item.instance == request.item.instance) {
            if (item != request.item) return {Status::InvalidInput};
            unchanged = true;
        }
        occupied |= item.slots;
        groups |= item.groups;
    }
    if (unchanged) return {Status::Unchanged};

    const auto remove = [&](Item item) {
        if (!equip) return item.instance == request.item.instance;
        return (item.slots & request.item.slots) || (item.groups & request.item.groups);
    };
    std::size_t count = 0;
    for (const Item item : equipped) {
        if (remove(item)) {
            occupied &= ~item.slots;
            ++count;
        }
    }
    if (!equip && !count) return {Status::NotEquipped};
    if (count > removed_ids.size()) return {Status::BufferTooSmall, count};
    std::size_t next = 0;
    for (const Item item : equipped) {
        if (remove(item)) removed_ids[next++] = item.instance;
    }
    if (equip) occupied |= request.item.slots;
    return {Status::Success, count, occupied};
}

} // namespace gametools::equipment
