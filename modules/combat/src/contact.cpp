#include <gametools/combat/contact.hpp>
#include <algorithm>

namespace gametools::combat {

ContactResult resolve_contact(Strike strike, Vitals before, Defense defense, Impact impact) noexcept {
    using enum DefenseOutcome;
    const ContactResult invalid{{HitStatus::InvalidInput, 0, 0, 0, before, false, false},
                                Inactive, Reaction::None, defense.stamina, defense.poise, false};
    if (defense.stamina < 0 || defense.poise < 0 || impact.block_cost < 0 ||
        impact.block_bp < 0 || impact.block_bp > full_bp || impact.poise_damage < 0)
        return invalid;

    auto outcome = Hit;
    std::int32_t reduction = 0;
    auto stamina = defense.stamina;
    if (before.hp == 0) {
        outcome = Inactive;
    } else if (defense.evading) {
        outcome = Evaded;
        reduction = full_bp;
    } else if (defense.in_arc && defense.parrying && impact.parryable) {
        outcome = Parried;
        reduction = full_bp;
    } else if (defense.in_arc && defense.blocking && impact.blockable) {
        if (stamina >= impact.block_cost) {
            outcome = Blocked;
            stamina -= impact.block_cost;
            reduction = impact.block_bp;
        } else {
            outcome = GuardBroken;
            stamina = 0;
        }
    }

    // 免伤和倒地仍走同一入口，非法分量不能消耗体力或触发事件。
    const auto hit = resolve_strike(strike, before, reduction);
    if (hit.status != HitStatus::Success) return invalid;

    // 削韧独立于扣血，护盾可吸收伤害但不抵消冲击。
    auto poise = defense.poise;
    if (outcome == Hit || outcome == GuardBroken) poise -= std::min(poise, impact.poise_damage);
    const bool broken = defense.poise > 0 && poise == 0;
    auto reaction = Reaction::None;
    if (hit.downed_now) reaction = Reaction::Down;
    else if (broken || outcome == GuardBroken) reaction = Reaction::Stagger;
    return {hit, outcome, reaction, stamina, poise, broken};
}

} // namespace gametools::combat
