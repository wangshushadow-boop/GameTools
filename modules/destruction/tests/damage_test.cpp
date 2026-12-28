#include <gametools/destruction/damage.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace gametools::destruction;
using S = DamageStatus;

void check(const DamagePlan& actual, const DamagePlan& expected, int line) {
    if (actual != expected) {
        std::fprintf(stderr, "耐久计划不符，第 %d 行\n", line);
        std::exit(1);
    }
}
}

int main() {
    static_assert(remaining_durability(20, 0, 0) == 20);
    static_assert(remaining_durability(20, 2, 2) == 20);
    static_assert(remaining_durability(20, 1, UINT32_MAX) == 20);
    static_assert(remaining_durability(0, UINT32_MAX, 0) == 0);
    static_assert(remaining_durability(1, UINT32_MAX, 1) == 0);
    static_assert(remaining_durability(UINT32_MAX, UINT32_MAX, 1) == 1);
    constexpr auto first = remaining_durability(20, 12, 2);
    constexpr auto second = remaining_durability(first, 12, 2);
    static_assert(first == 10 && second == 0);

    constexpr TargetKey part{TargetKind::Part, 0}, joint{TargetKind::Joint, 0};
    constexpr TargetKey cell{TargetKind::Cell, UINT64_MAX}, missing{TargetKind::Joint, 99};
    std::array<Durability, 3> targets{{{cell, 20, 20}, {joint, 100, 100}, {part, 0, 1}}};
    const auto before = targets;
    const Hit repeated[]{{cell, 12, 2}, {cell, 12, 2}, {joint, 12, 2}, {joint, 12, 2}};
    check(plan_damage(targets, repeated), {S::Success, {{joint, 100, 80}, {cell, 20, second}}}, __LINE__);

    std::array<Hit, 7> hits{{{joint, 40, 0}, {cell, 12, 2}, {joint, 60, 0}, {part, 1, 0},
                             {cell, 12, 2}, {joint, 20, 0}, {cell, 1, UINT32_MAX}}};
    const auto saved = hits;
    const DamagePlan expected{S::Success, {{joint, 100, 0}, {cell, 20, 0}}};
    check(plan_damage(targets, hits), expected, __LINE__);
    if (hits != saved || targets != before) return 1;
    std::ranges::reverse(hits);
    check(plan_damage(targets, hits), expected, __LINE__);
    check(plan_damage({}, {}), {S::Success}, __LINE__);
    const Hit blocked[]{{joint, 10, 10}, {cell, 1, 2}, {part, UINT32_MAX, 0}};
    check(plan_damage(targets, blocked), {S::Success}, __LINE__);
    hits.back().key = missing;
    check(plan_damage(targets, hits), {S::MissingTarget}, __LINE__);
    hits[0].key.kind = static_cast<TargetKind>(42);
    check(plan_damage(targets, hits), {S::InvalidInput}, __LINE__);
    const Durability bad[]{{joint, 1, 1}, {joint, 0, 5}};
    check(plan_damage(bad, {}), {S::InvalidInput}, __LINE__);
    const Durability zero[]{{part, 0, 0}};
    check(plan_repair(zero, {}), {S::InvalidInput}, __LINE__);
    const Durability over[]{{part, 2, 1}};
    check(plan_damage(over, {}), {S::InvalidInput}, __LINE__);

    if (targets != before) return 2;
    targets[1] = {joint, 1, UINT32_MAX};
    const auto damaged = targets;
    const Repair fix[]{{joint, UINT32_MAX}, {joint, UINT32_MAX}};
    check(plan_repair(targets, fix), {S::Success, {{joint, 1, UINT32_MAX}}}, __LINE__);
    const Hit lethal[]{{joint, UINT32_MAX, 1}};
    check(plan_damage(targets, lethal), {S::Success, {{joint, 1, 0}}}, __LINE__);
    Repair mixed[]{{joint, 1}, {cell, 1}};
    check(plan_repair(targets, mixed), {S::AlreadyFull}, __LINE__);
    mixed[1] = {part, 1};
    check(plan_repair(targets, mixed), {S::Destroyed}, __LINE__);
    mixed[1] = {missing, 0};
    check(plan_repair(targets, mixed), {S::InvalidInput}, __LINE__);
    return targets == damaged ? 0 : 3;
}
