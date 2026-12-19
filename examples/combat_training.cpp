#include <gametools/combat/heal.hpp>
#include <gametools/combat/hit_window.hpp>
#include <gametools/combat/strike.hpp>
#include <array>

int main() {
    using namespace gametools::combat;
    // 训练兽的三段普攻、满蓄力和倒地后追击。两条路径各自推进，实际接入时只提交一次。
    constexpr std::array power{20, 25, 35, 60, 20};
    constexpr std::array expected_hp{100, 75, 40, 0, 0};
    Vitals target{120, 0};
    auto legacy_hp = target.hp;
    for (std::size_t i = 0; i < power.size(); ++i) {
        const DamagePart part[]{{power[i]}};
        const auto old = resolve_hit(power[i], 0, false, 15000, 0, legacy_hp);
        const auto next = resolve_strike({part, false, 15000}, target);
        if (old.status != HitStatus::Success || next.status != old.status ||
            next.damage != old.damage || next.applied != old.applied || next.after.hp != old.hp_after ||
            next.downed_now != old.downed_now || next.after.hp != expected_hp[i] ||
            next.downed_now != (i == 3) || (i == 3 && next.applied != 40)) return 1;
        legacy_hp = old.hp_after;
        target = next.after;
    }
    if (resolve_heal(target.hp, 120, 20) != HealResult{HitStatus::Success, 0, 0}) return 2;
    for (const int armor : {0, 2}) {
        const DamagePart counter[]{{12, armor}};
        const auto hit = resolve_strike({counter}, {100, 0});
        if (hit.status != HitStatus::Success || hit.applied != 12 - armor) return 3;
    }

    // 一大步跨过两个有效段。这里每段恰好有一次接触，按先后顺序消耗护盾。
    constexpr HitWindow windows[]{{100, 160}, {240, 280}};
    constexpr DamagePart attacks[]{{20}, {35}};
    constexpr Vitals expected[]{{60, 10}, {35, 0}};
    HitSlice slices[2]{};
    const auto step = collect_hit_slices(windows, 300, 90, 300, slices);
    if (step.status != WindowStatus::Success || step.count != 2) return 4;
    target = {60, 30};
    for (std::size_t i = 0; i < step.count; ++i) {
        if (slices[i].segment != i) return 5;
        const auto hit = resolve_strike({std::span{attacks}.subspan(i, 1)}, target);
        if (hit.status != HitStatus::Success || hit.after != expected[i] ||
            hit.shield_broken_now != (i == 1)) return 6;
        target = hit.after;
    }
    if (resolve_heal(target.hp, 60, 40) != HealResult{HitStatus::Success, 25, 60}) return 7;

    DamagePart mixed[]{{100, 20, 5, 2500}, {10}};
    const Strike strike{mixed, true, 15000};
    target = {60, 30};
    const auto preview = resolve_strike(strike, target);
    if (preview != StrikeResult{HitStatus::Success, 110, 30, 60, {0, 0}, true, true}) return 8;
    mixed[1].attack = -1;
    const auto rejected = resolve_strike(strike, target);
    if (rejected.status != HitStatus::InvalidInput || rejected.after != target) return 9;
    mixed[1].attack = 10;
    const auto confirmed = resolve_strike(strike, target);
    if (confirmed != preview) return 10;
    target = confirmed.after;
    return target == Vitals{} ? 0 : 11;
}
