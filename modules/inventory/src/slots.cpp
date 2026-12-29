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
    return required_writes(slots, {}, incoming);
}

std::optional<std::size_t> required_writes(std::span<const Slot> slots,
    std::span<const Incoming> repeated, std::span<const Incoming> delivery) noexcept {
    if (delivery.size() > slots.size() || !std::all_of(slots.begin(), slots.end(), valid) ||
        (!repeated.empty() && slots.empty()))
        return std::nullopt;
    auto free = std::size_t(std::count_if(slots.begin(), slots.end(), empty));
    std::size_t clears = 0, needed = 0;
    const auto include = [&](Incoming item, bool single, bool temporary) {
        auto room = item.limit - item.count;
        std::size_t stacks = 0;
        for (const auto& slot : slots) {
            if (empty(slot) || slot.item != item.item) continue;
            if (!slot.stackable) return false;
            ++stacks;
            room = slot.count > room ? -1 : room - slot.count;
        }
        auto kept = room < 0 ? keep_smallest(slots, item.item, item.limit - item.count) : stacks;
        if (single && kept) kept = 1;
        clears += stacks - kept;
        if (temporary) {
            // 常驻堆占满所有格。临时堆在此之前移走，格位可以复用。
            if (kept) ++free;
            else needed = std::max(needed, std::size_t{1});
        } else if (!kept) ++needed;
        return true;
    };

    const auto contains = [](std::span<const Incoming> entries, std::uint32_t id) {
        return std::any_of(entries.begin(), entries.end(), [id](auto entry) { return entry.item == id; });
    };
    for (std::size_t i = 0; i < delivery.size(); ++i) {
        const auto& item = delivery[i];
        if (item.count <= 0 || item.count > item.limit || contains(delivery.first(i), item.item))
            return std::nullopt;
        if (!contains(repeated, item.item) && !include(item, false, false)) return std::nullopt;
    }

    std::size_t writes = 0, permanent = delivery.size();
    for (std::size_t i = 0; i < repeated.size(); ++i) {
        auto item = repeated[i];
        if (item.count <= 0 || item.limit <= 0 || contains(repeated.first(i), item.item))
            return std::nullopt;
        std::int64_t total = item.count;
        for (const auto& last : delivery) {
            if (last.item != item.item) continue;
            if (last.limit != item.limit) return std::nullopt;
            total += last.count;
        }
        // 先逐类完成超出格数的临时堆，移走后复用同一格。末批同种材料只计一格。
        const bool temporary = total == item.count && permanent >= slots.size();
        if (total == item.count && !temporary) ++permanent;
        const auto rounds = (total - 1) / item.limit;
        const auto cost = std::uint64_t(item.count) + rounds + temporary;
        if (cost > std::numeric_limits<std::size_t>::max() - writes) return std::nullopt;
        writes += std::size_t(cost);
        item.count = std::int32_t(total - rounds * item.limit);
        if (!include(item, rounds || temporary, temporary)) return std::nullopt;
    }
    // 清除超量堆同时也腾出了格位，不能重复计数。
    const auto moves = std::max(clears, needed > free ? needed - free : 0);
    if (writes > std::numeric_limits<std::size_t>::max() - moves) return std::nullopt;
    return moves + writes;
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
