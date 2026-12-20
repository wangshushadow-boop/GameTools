#include <gametools/action/action.hpp>
#include <array>
#include <cstdio>
#include <type_traits>

namespace {
using namespace gametools::action;
using Groups = std::array<Slot, 3>;

constexpr Mask ground = 1, frozen = 2, armored = 4, hit = 8, leap = Mask{1} << 63;
constexpr Spec swing{1, 0, 12, 600, ground, frozen, armored, hit};
constexpr Spec jump{2, 0, 13, 250, ground, frozen, 0, leap};
constexpr Spec shield{3, 1, 99, 100, 0, 0, 0, leap};
constexpr Window windows[]{{50, 100, hit}, {75, 200, leap}};
constexpr Pending queued{9, 5, 200, 71};

static_assert(std::is_trivially_copyable_v<Slot>);

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%s failed at %d\n", #expr, __LINE__); return false; } } while (false)

bool admission() {
    Groups groups{};
    const auto initial = groups;
    CHECK(start(groups, swing, 0).status == Status::MissingTags);
    CHECK(start(groups, swing, ground | frozen).status == Status::BlockedTags);
    CHECK(decide(groups, swing, 0, {}, BufferMode::OnConflict).status == Status::MissingTags);
    CHECK(decide(groups, swing, 0, {}, BufferMode::WhenBlocked).status == Status::Buffered);
    CHECK(decide(groups, swing, ground, {}, static_cast<BufferMode>(90)).status == Status::InvalidInput);
    CHECK(decide(groups, {1, 0, 3, 100, ground, ground}, ground, {}, BufferMode::WhenBlocked).status == Status::InvalidInput);
    CHECK(start(groups, {0, 0, 5, 200}, ground).status == Status::InvalidInput);
    CHECK(start(groups, {1, 0, 2, 0}, ground).status == Status::InvalidInput);
    CHECK(start(groups, {1, 3, 2, 10}, ground).status == Status::InvalidInput);
    CHECK(decide(groups, swing, ground).status == Status::Started);
    CHECK(groups == initial);
    CHECK(start(groups, swing, ground).status == Status::Started);
    CHECK(groups[0].active.serial == 1 && granted_tags(groups) == armored);
    // 两个独立槽可并发。另一个动作可读取全身动作授予的临时标签。
    CHECK(start(groups, {4, 2, 2, 70, armored, 0, ground}, 0).accepted());
    CHECK(granted_tags(groups) == (ground | armored));
    const auto running = groups;
    CHECK(exclude(groups, 0, 2) == Status::Conflict);
    CHECK(exclude(groups, 1, 1) == Status::InvalidInput);
    CHECK(exclude(groups, 1, 3) == Status::InvalidInput);
    CHECK(groups == running);
    CHECK(exclude(groups, 0, 1) == Status::Success);
    CHECK(groups[0].excludes == 2 && groups[1].excludes == 1);
    const auto blocked = groups;
    const auto other = start(groups, shield, ground, windows);
    CHECK(other.status == Status::Conflict && other.blocking_group == 0);
    CHECK(decide(groups, shield, ground, {}, BufferMode::OnConflict).status == Status::Buffered);
    CHECK(groups == blocked);
    CHECK(exclude(groups, 1, 0, false) == Status::Success);
    CHECK(start(groups, shield, ground).accepted());
    return true;
}

bool interruption() {
    Groups groups{};
    CHECK(cancel_mask(49, windows) == 0 && cancel_mask(50, windows) == hit);
    CHECK(cancel_mask(75, windows) == (hit | leap) && cancel_mask(100, windows) == leap);
    CHECK(cancel_mask(200, windows) == 0);
    constexpr Window invalid[]{{-10, 100, hit}, {30, 30, leap}, {50, 2, hit}};
    CHECK(cancel_mask(20, invalid) == 0);
    CHECK(start(groups, swing, ground).accepted());
    CHECK(advance(groups, 0, 74) == Status::Advanced);
    const auto locked = groups;
    CHECK(start(groups, jump, ground, windows).status == Status::Occupied);
    CHECK(decide(groups, jump, ground, windows, BufferMode::OnConflict).status == Status::Buffered);
    CHECK(advance(groups, 0, 50, true) == Status::Success);
    CHECK(advance(groups, 0, -1) == Status::InvalidInput);
    CHECK(advance(groups, 3, 1) == Status::InvalidInput);
    CHECK(finish(groups, 0) == Status::NotComplete && groups == locked);
    CHECK(advance(groups, 0, 1) == Status::Advanced);
    const auto before = groups;
    auto equal = jump;
    equal.priority = swing.priority;
    CHECK(start(groups, equal, ground, windows).status == Status::Occupied);
    CHECK(start(groups, jump, frozen | ground, windows).status == Status::BlockedTags);
    CHECK(decide(groups, jump, ground, windows).status == Status::Interrupted && groups == before);
    CHECK(start(groups, jump, ground, windows).status == Status::Interrupted);
    CHECK(groups[0].active.id == jump.id && groups[0].active.serial == 2);
    CHECK(groups[0].active.elapsed_ms == 0 && groups[0].active.remaining_ms() == 250);
    CHECK(granted_tags(groups) == 0);
    CHECK(cancel(groups, 0) == Status::Success && groups[0].active.serial == 2);
    CHECK(cancel(groups, 0) == Status::Idle && finish(groups, 0) == Status::Idle);

    CHECK(start(groups, swing, ground).accepted());
    CHECK(advance(groups, 0, 599) == Status::Advanced && groups[0].active.remaining_ms() == 1);
    CHECK(advance(groups, 0, INT64_MAX) == Status::Completed);
    CHECK(groups[0].active.complete() && groups[0].active.elapsed_ms == 600 && granted_tags(groups) == 0);
    CHECK(advance(groups, 0, 1) == Status::Success);
    const Window late[]{{0, 900, leap}};
    CHECK(start(groups, jump, ground, late).status == Status::Occupied);
    CHECK(finish(groups, 0) == Status::Success && groups[0].active.serial == 3);
    CHECK(advance(groups, 0, 1) == Status::Idle);
    return true;
}

bool inputs() {
    Groups groups{};
    CHECK(peek(groups, 0, 0).status == Status::Empty);
    CHECK(offer(groups, 0, queued, 20) == Status::Success);
    const auto before = groups;
    CHECK(offer(groups, 0, {1, 5, 260, 1}, 21) == Status::LowerPriority);
    CHECK(offer(groups, 0, {2, 4, 320, 1}, 21) == Status::LowerPriority);
    CHECK(offer(groups, 0, {3, 9, 21, 1}, 21) == Status::Expired);
    CHECK(offer(groups, 3, queued, 0) == Status::InvalidInput);
    CHECK(offer(groups, 0, {}, 0) == Status::InvalidInput);
    CHECK(take(groups, 0, -1).status == Status::InvalidInput);
    CHECK(peek(groups, 0, 199).input == queued);
    CHECK(peek(groups, 0, 200).status == Status::Expired);
    CHECK(take(groups, 0, 200).status == Status::Expired && groups == before);
    CHECK(offer(groups, 0, {2, 1, 210}, 200) == Status::Success);
    constexpr Pending higher{3, 2, 220, UINT64_MAX};
    CHECK(offer(groups, 0, higher, 201) == Status::Success);
    CHECK(start(groups, swing, ground).accepted() && cancel(groups, 0) == Status::Success);
    CHECK(take(groups, 0, 202).input == higher && take(groups, 0, 202).status == Status::Empty);
    CHECK(offer(groups, 1, queued, 0) == Status::Success);
    CHECK(exclude(groups, 1, 2) == Status::Success);
    CHECK(reset(groups) == Status::Success);
    CHECK(peek(groups, 1, 0).status == Status::Empty && groups[0].active.serial == 1 && groups[1].excludes == 4);
    return true;
}

bool single_group_rewind() {
    Groups groups{}, saved{};
    CHECK(exclude(groups, 1, 2) == Status::Success);
    CHECK(start(groups, {7, 0, 1, 100}, 0).accepted());
    CHECK(start(groups, {7, 1, 1, 100}, 0).accepted());
    CHECK(offer(groups, 1, queued, 0) == Status::Success);
    CHECK(capture(groups, saved) == Status::Success);
    // 两组独立计序，时间线可能完全相同。调用方按目标组取回退点。
    CHECK(saved[0].active == saved[1].active);
    const auto point = saved[1].active;
    CHECK(advance(groups, 0, 20) == Status::Advanced);
    CHECK(advance(groups, 1, 50) == Status::Advanced);
    CHECK(take(groups, 1, 50).input == queued);
    auto expected = groups;
    auto bad = point;
    ++bad.id;
    CHECK(rewind(groups, 1, bad) == Status::Mismatch && groups == expected);
    bad = point;
    ++bad.priority;
    CHECK(rewind(groups, 1, bad) == Status::Mismatch && groups == expected);
    bad = point;
    bad.granted = armored;
    CHECK(rewind(groups, 1, bad) == Status::Mismatch && groups == expected);
    bad = point;
    bad.elapsed_ms = -1;
    CHECK(rewind(groups, 1, bad) == Status::InvalidInput && groups == expected);

    expected[1].active.elapsed_ms = point.elapsed_ms;
    CHECK(rewind(groups, 1, point) == Status::Success && groups == expected);
    CHECK(peek(groups, 1, 50).status == Status::Empty);
    return true;
}

bool snapshots() {
    Groups groups{}, saved{};
    CHECK(exclude(groups, 0, 1) == Status::Success);
    CHECK(start(groups, swing, ground).accepted());
    CHECK(offer(groups, 1, queued, 0) == Status::Success);
    CHECK(capture(groups, saved) == Status::Success && saved == groups);
    CHECK(advance(groups, 0, 100) == Status::Advanced);
    CHECK(rewind(groups, 0, saved[0].active) == Status::Success && groups == saved);
    auto forged = saved[0].active;
    ++forged.elapsed_ms;
    CHECK(rewind(groups, 0, forged) == Status::Mismatch && groups == saved);
    forged = saved[0].active;
    ++forged.duration_ms;
    CHECK(rewind(groups, 0, forged) == Status::Mismatch && groups == saved);
    CHECK(cancel(groups, 0) == Status::Success && start(groups, swing, ground).accepted());
    const auto fresh = groups;
    CHECK(rewind(groups, 0, saved[0].active) == Status::Mismatch && groups == fresh);
    CHECK(restore(groups, saved) == Status::Success && groups == saved);
    CHECK(capture(groups, std::span{saved}.first(2)) == Status::InvalidInput && saved == groups);
    CHECK(restore(groups, groups) == Status::InvalidInput && groups == saved);
    const auto invalid = [&](Groups bad) {
        return restore(groups, bad) != Status::Success && groups == saved;
    };
    auto bad = saved;
    bad[2].active.granted = 2;
    CHECK(invalid(bad));
    bad = saved;
    bad[0].active.elapsed_ms = 601;
    CHECK(invalid(bad));
    bad = saved;
    bad[1].active = bad[0].active;
    CHECK(invalid(bad));
    bad = saved;
    bad[1].pending.expires_ms = 0;
    CHECK(invalid(bad));
    bad = saved;
    bad[2].excludes = 1;
    CHECK(invalid(bad));
    bad = saved;
    bad[0].excludes = 8;
    CHECK(capture(bad, groups) == Status::InvalidInput && groups == saved);
    return true;
}

bool limits() {
    std::array<Slot, 65> groups{};
    CHECK(exclude(groups, 0, 63) == Status::InvalidInput);
    CHECK(start({}, swing, ground).status == Status::InvalidInput);
    auto valid = std::span{groups}.first(64);
    CHECK(exclude(valid, 0, 63) == Status::Success && groups[0].excludes == (Mask{1} << 63));
    CHECK(start(valid, {8, 63, 0, INT64_MAX}, 0).accepted());
    CHECK(advance(valid, 63, 1) == Status::Advanced);
    CHECK(advance(valid, 63, INT64_MAX) == Status::Completed);
    CHECK(decide(valid, swing, ground).blocking_group == 63);
    CHECK(finish(valid, 63) == Status::Success);
    groups[0].active.serial = UINT32_MAX - 1;
    CHECK(start(valid, swing, ground).accepted());
    CHECK(cancel(valid, 0) == Status::Success);
    const auto before = groups;
    CHECK(start(valid, swing, ground).status == Status::Overflow && groups == before);
    return true;
}
} // namespace

int main() {
    return admission() && interruption() && inputs() && single_group_rewind() && snapshots() && limits() ? 0 : 1;
}
