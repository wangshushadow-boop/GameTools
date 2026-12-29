#include <gametools/inventory/slots.hpp>
#include <algorithm>
#include <limits>

namespace gametools::inventory {
namespace {

constexpr auto max_count = std::numeric_limits<std::int32_t>::max();

bool valid(const Slot& slot) noexcept {
    return slot.count >= 0 && (slot.stackable || slot.count <= 1);
}

bool empty(const Slot& slot) noexcept {
    return !slot.count;
}

// 优先保留小堆，同样的剩余数量能保留最多格。按堆大小分组扫描，不排序或分配临时数组。
std::size_t keep_smallest(std::span<const Slot> slots, std::uint32_t item, std::int32_t room) noexcept {
    std::size_t kept = 0;
    std::int32_t previous = 0;
    while (room > previous) {
        std::int32_t smallest = 0;
        std::size_t copies = 0;
        for (const auto& slot : slots) {
            if (slot.item != item || slot.count <= previous || slot.count > room) continue;
            if (!smallest || slot.count < smallest) {
                smallest = slot.count;
                copies = 0;
            }
            if (slot.count == smallest) ++copies;
        }
        if (!smallest) break;
        const auto take = std::min(copies, std::size_t(room / smallest));
        kept += take;
        room -= std::int32_t(take) * smallest;
        previous = smallest;
    }
    return kept;
}

} // namespace

std::optional<std::size_t> minimum_clears(std::span<const Slot> slots,
    std::span<const Incoming> incoming) noexcept {
    if (incoming.size() > slots.size() || !std::all_of(slots.begin(), slots.end(), valid))
        return std::nullopt;
    const auto free = std::size_t(std::count_if(slots.begin(), slots.end(), empty));
    std::size_t clears = 0, needed = 0;
    for (std::size_t i = 0; i < incoming.size(); ++i) {
        const auto& item = incoming[i];
        if (item.count <= 0 || item.count > item.limit) return std::nullopt;
        for (const auto& prior : incoming.first(i))
            if (prior.item == item.item) return std::nullopt;

        auto room = item.limit - item.count;
        std::size_t stacks = 0;
        for (const auto& slot : slots) {
            if (empty(slot) || slot.item != item.item) continue;
            if (!slot.stackable) return std::nullopt;
            ++stacks;
            room = slot.count > room ? -1 : room - slot.count;
        }
        const auto kept = room < 0 ? keep_smallest(slots, item.item, item.limit - item.count) : stacks;
        clears += stacks - kept;
        if (!kept) ++needed;
    }
    // 清空某种物品的最后一堆后，来货要重新占一格。每种来货至多保留一格即可，
    // 其余格都能移走，因此缺格数与超量所需清理数取较大值即可同时满足两项约束。
    return std::max(clears, needed > free ? needed - free : 0);
}

SlotStatus move_slot(Slot& from, Slot& to, std::int32_t amount) noexcept {
    if (&from == &to || !valid(from) || !valid(to) || amount <= 0 || amount > from.count)
        return SlotStatus::InvalidInput;
    if (to.count && to.item == from.item && from.stackable && to.stackable) {
        if (amount > max_count - to.count) return SlotStatus::Overflow;
        to.count += amount;
        from.count -= amount;
        if (!from.count) from = {};
    } else if (amount == from.count) {
        std::swap(from, to);
    } else {
        if (to.count) return SlotStatus::NoCapacity;
        to = {from.item, amount};
        from.count -= amount;
    }
    return SlotStatus::Success;
}

SlotStatus reconcile_slots(std::span<Slot> slots, std::span<const Slot> targets) noexcept {
    if (!std::all_of(slots.begin(), slots.end(), valid)) return SlotStatus::InvalidInput;
    // 先算扣料能腾出多少格，目标顺序不影响能否整笔放下。
    auto free = std::size_t(std::count_if(slots.begin(), slots.end(), empty));
    std::size_t new_stacks = 0;
    for (std::size_t i = 0; i < targets.size(); ++i) {
        const auto& target = targets[i];
        if (!valid(target) || (!target.stackable && !target.count)) return SlotStatus::InvalidInput;
        for (const auto& previous : targets.first(i))
            if (previous.item == target.item) return SlotStatus::InvalidInput;
        auto left = target.count;
        for (const auto& slot : slots) {
            if (!slot.count || slot.item != target.item) continue;
            if (!target.stackable || !slot.stackable) return SlotStatus::InvalidInput;
            if (!left) ++free;
            left -= std::min(slot.count, left);
        }
        if (left && left == target.count) ++new_stacks;
    }
    if (new_stacks > free) return SlotStatus::NoCapacity;

    // 从后堆扣，增量补第一堆，最后才按目标顺序分配新堆。
    for (const auto& target : targets) {
        Slot* first = nullptr;
        auto left = target.count;
        for (auto& slot : slots) {
            if (!slot.count || slot.item != target.item) continue;
            slot.count = std::min(slot.count, left);
            left -= slot.count;
            if (!slot.count) slot = {};
            else if (!first) first = &slot;
        }
        if (first) first->count += left;
    }
    auto next = slots.begin();
    for (const auto& target : targets) {
        if (!new_stacks) break;
        if (!target.count || std::any_of(slots.begin(), slots.end(), [&](const Slot& slot) {
            return slot.count && slot.item == target.item;
        })) continue;
        next = std::find_if(next, slots.end(), empty);
        *next++ = target;
        --new_stacks;
    }
    return SlotStatus::Success;
}

SlotStatus sort_slots(std::span<Slot> slots) noexcept {
    // 小背包先检查合堆上限，再原地归并。拒绝时保留所有格位和实例。
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const auto& slot = slots[i];
        if (!valid(slot)) return SlotStatus::InvalidInput;
        if (!slot.count || !slot.stackable) continue;
        auto sum = slot.count;
        for (const auto& prior : slots.first(i)) {
            if (!prior.count || prior.item != slot.item || !prior.stackable) continue;
            if (prior.count > max_count - sum) return SlotStatus::Overflow;
            sum += prior.count;
        }
    }
    std::size_t used = 0;
    for (const auto slot : slots) {
        if (!slot.count) continue;
        auto at = used;
        while (at && slots[at - 1].item > slot.item) --at;
        if (at && slot.stackable && slots[at - 1].item == slot.item && slots[at - 1].stackable) {
            slots[at - 1].count += slot.count;
            continue;
        }
        for (auto i = used; i > at; --i) slots[i] = slots[i - 1];
        slots[at] = slot;
        ++used;
    }
    for (auto& slot : slots.subspan(used)) slot = {};
    return SlotStatus::Success;
}

SlotStatus shrink_slots(std::span<Slot> slots, std::size_t capacity) noexcept {
    if (capacity > slots.size() || !std::all_of(slots.begin(), slots.end(), valid))
        return SlotStatus::InvalidInput;
    if (std::size_t(std::count_if(slots.begin(), slots.end(), empty)) < slots.size() - capacity)
        return SlotStatus::NoCapacity;
    auto next = slots.begin();
    for (auto& slot : slots.subspan(capacity)) {
        if (!slot.count) continue;
        next = std::find_if(next, slots.end(), empty);
        std::swap(*next++, slot);
    }
    return SlotStatus::Success;
}

SlotStatus exchange_equipped(std::span<Slot> bag, Slot& equipped, std::size_t index,
    std::size_t old_capacity, std::size_t next_capacity) noexcept {
    if (index >= old_capacity || old_capacity > bag.size() || next_capacity > bag.size())
        return SlotStatus::InvalidInput;
    auto& incoming = bag[index];
    const auto single = [](const Slot& slot) { return empty(slot) || (!slot.stackable && slot.count == 1); };
    if (!single(equipped) || !single(incoming) || (empty(equipped) && empty(incoming)) ||
        std::any_of(bag.begin(), bag.end(), [&](const Slot& slot) { return &slot == &equipped; }) ||
        !std::all_of(bag.begin() + old_capacity, bag.end(), empty))
        return SlotStatus::InvalidInput;

    // 原格也可能在即将失效的区域。先交换再整理，缩容失败时只需还原这一对格位。
    std::swap(incoming, equipped);
    const auto status = shrink_slots(bag, next_capacity);
    if (status != SlotStatus::Success) std::swap(incoming, equipped);
    return status;
}

} // namespace gametools::inventory
