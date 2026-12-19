#include <gametools/action/action.hpp>
#include <algorithm>
#include <bit>
#include <functional>

namespace gametools::action {
namespace {

bool valid_group(std::span<const Slot> slots, std::uint32_t group) noexcept {
    return slots.size() <= 64 && group < slots.size();
}

bool valid_clock(const Timeline& clock) noexcept {
    if (!clock.id) return clock == Timeline{0, clock.serial};
    return clock.serial && clock.duration_ms > 0 &&
           clock.elapsed_ms >= 0 && clock.elapsed_ms <= clock.duration_ms;
}

bool valid_input(const Pending& input) noexcept {
    return input.id ? input.expires_ms > 0 : input == Pending{};
}

bool valid_slots(std::span<const Slot> slots) noexcept {
    if (slots.empty() || slots.size() > 64) return false;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const auto& slot = slots[i];
        if (!valid_clock(slot.active) || !valid_input(slot.pending)) return false;
        const Mask own = Mask{1} << i;
        if (own & slot.excludes) return false;
        for (Mask peers = slot.excludes; peers; peers &= peers - 1) {
            const auto peer = static_cast<std::size_t>(std::countr_zero(peers));
            if (peer >= slots.size() || !(slots[peer].excludes & own) ||
                (slot.active.id && slots[peer].active.id)) return false;
        }
    }
    return true;
}

Status clear_clock(std::span<Slot> slots, std::uint32_t group, bool require_complete) noexcept {
    if (!valid_group(slots, group)) return Status::InvalidInput;
    auto& clock = slots[group].active;
    if (!valid_clock(clock)) return Status::InvalidInput;
    if (!clock.id) return Status::Idle;
    if (require_complete && !clock.complete()) return Status::NotComplete;
    clock = Timeline{0, clock.serial};
    return Status::Success;
}

} // namespace

Status exclude(std::span<Slot> slots, std::uint32_t a, std::uint32_t b, bool enabled) noexcept {
    if (a == b || !valid_group(slots, a) || !valid_group(slots, b) || !valid_slots(slots)) {
        return Status::InvalidInput;
    }
    if (enabled && slots[a].active.id && slots[b].active.id) return Status::Conflict;
    const Mask bit_a = Mask{1} << a, bit_b = Mask{1} << b;
    if (enabled) {
        slots[a].excludes |= bit_b;
        slots[b].excludes |= bit_a;
    } else {
        slots[a].excludes &= ~bit_b;
        slots[b].excludes &= ~bit_a;
    }
    return Status::Success;
}

Mask granted_tags(std::span<const Slot> slots) noexcept {
    Mask tags = 0;
    for (const auto& slot : slots) {
        if (slot.active.id && slot.active.elapsed_ms < slot.active.duration_ms) tags |= slot.active.granted;
    }
    return tags;
}

Mask cancel_mask(std::int64_t elapsed_ms, std::span<const Window> windows) noexcept {
    Mask result = 0;
    for (const auto& window : windows) {
        if (window.begin_ms >= 0 && window.begin_ms <= elapsed_ms && elapsed_ms < window.end_ms) {
            result |= window.mask;
        }
    }
    return result;
}

Decision decide(std::span<const Slot> slots, const Spec& spec, Mask tags,
                std::span<const Window> windows, BufferMode mode) noexcept {
    if (!valid_group(slots, spec.group) || !spec.id || spec.duration_ms <= 0 ||
        (spec.required & spec.blocked) || !valid_slots(slots) ||
        (mode != BufferMode::Never && mode != BufferMode::OnConflict && mode != BufferMode::WhenBlocked)) {
        return {Status::InvalidInput};
    }
    const auto& slot = slots[spec.group];
    const auto& old = slot.active;
    if (old.serial == UINT32_MAX) return {Status::Overflow};

    tags |= granted_tags(slots);
    if ((tags & spec.required) != spec.required || (tags & spec.blocked)) {
        if (mode == BufferMode::WhenBlocked) return {Status::Buffered};
        return {(tags & spec.blocked) ? Status::BlockedTags : Status::MissingTags};
    }

    for (Mask peers = slot.excludes; peers; peers &= peers - 1) {
        const auto other = static_cast<std::uint32_t>(std::countr_zero(peers));
        if (slots[other].active.id) {
            return {mode == BufferMode::Never ? Status::Conflict : Status::Buffered, other};
        }
    }
    if (!old.id) return {Status::Started};
    if (!old.complete() && spec.priority > old.priority && (spec.category & cancel_mask(old.elapsed_ms, windows))) {
        return {Status::Interrupted, spec.group};
    }
    return {mode == BufferMode::Never ? Status::Occupied : Status::Buffered, spec.group};
}

Decision start(std::span<Slot> slots, const Spec& spec, Mask tags, std::span<const Window> windows) noexcept {
    const auto result = decide(slots, spec, tags, windows);
    if (result.accepted()) {
        auto& clock = slots[spec.group].active;
        clock = {spec.id, clock.serial + 1, spec.priority, spec.duration_ms, 0, spec.granted};
    }
    return result;
}

Status advance(std::span<Slot> slots, std::uint32_t group, std::int64_t delta_ms, bool paused) noexcept {
    if (!valid_group(slots, group) || delta_ms < 0) return Status::InvalidInput;
    auto& clock = slots[group].active;
    if (!valid_clock(clock)) return Status::InvalidInput;
    if (!clock.id) return Status::Idle;
    if (clock.complete() || paused || !delta_ms) return Status::Success;
    // 先限幅，避免 elapsed_ms 与大步长相加溢出。只在首次抵达终点时通知。
    clock.elapsed_ms += std::min(delta_ms, clock.remaining_ms());
    return clock.complete() ? Status::Completed : Status::Advanced;
}

Status finish(std::span<Slot> slots, std::uint32_t group) noexcept {
    return clear_clock(slots, group, true);
}

Status cancel(std::span<Slot> slots, std::uint32_t group) noexcept {
    return clear_clock(slots, group, false);
}

Status reset(std::span<Slot> slots) noexcept {
    if (!valid_slots(slots)) return Status::InvalidInput;
    for (auto& slot : slots) {
        slot.active = Timeline{0, slot.active.serial};
        slot.pending = {};
    }
    return Status::Success;
}

Status offer(std::span<Slot> slots, std::uint32_t group, Pending input, std::int64_t now_ms) noexcept {
    if (!valid_group(slots, group) || now_ms < 0 || !input.id || !valid_input(input)) return Status::InvalidInput;
    auto& old = slots[group].pending;
    if (!valid_input(old)) return Status::InvalidInput;
    if (now_ms >= input.expires_ms) return Status::Expired;
    if (old.id && now_ms < old.expires_ms && input.priority <= old.priority) return Status::LowerPriority;
    old = input;
    return Status::Success;
}

InputResult peek(std::span<const Slot> slots, std::uint32_t group, std::int64_t now_ms) noexcept {
    if (!valid_group(slots, group) || now_ms < 0) return {Status::InvalidInput};
    const auto& input = slots[group].pending;
    if (!valid_input(input)) return {Status::InvalidInput};
    if (!input.id) return {Status::Empty};
    if (now_ms >= input.expires_ms) return {Status::Expired};
    return {Status::Success, input};
}

InputResult take(std::span<Slot> slots, std::uint32_t group, std::int64_t now_ms) noexcept {
    const auto result = peek(slots, group, now_ms);
    if (result.status == Status::Success) slots[group].pending = {};
    return result;
}

Status capture(std::span<const Slot> slots, std::span<Slot> snapshot) noexcept {
    if (slots.size() != snapshot.size() || !valid_slots(slots)) return Status::InvalidInput;
    const std::less<const Slot*> before;
    if (before(slots.data(), snapshot.data() + snapshot.size()) &&
        before(snapshot.data(), slots.data() + slots.size())) return Status::InvalidInput;
    std::copy(slots.begin(), slots.end(), snapshot.begin());
    return Status::Success;
}

Status restore(std::span<Slot> slots, std::span<const Slot> snapshot) noexcept {
    if (slots.size() != snapshot.size()) return Status::InvalidInput;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (slots[i].excludes != snapshot[i].excludes) return Status::Mismatch;
    }
    return capture(snapshot, slots);
}

Status rewind(std::span<Slot> slots, std::uint32_t group, const Timeline& point) noexcept {
    if (!valid_group(slots, group) || !point.id || !valid_clock(point)) return Status::InvalidInput;
    auto& clock = slots[group].active;
    if (!valid_clock(clock)) return Status::InvalidInput;
    auto target = clock;
    target.elapsed_ms = point.elapsed_ms;
    if (target != point || point.elapsed_ms > clock.elapsed_ms) return Status::Mismatch;
    clock.elapsed_ms = point.elapsed_ms;
    return Status::Success;
}

} // namespace gametools::action
