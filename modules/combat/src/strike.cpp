#include <gametools/combat/strike.hpp>
#include <algorithm>

namespace gametools::combat {

StrikeResult resolve_strike(Strike strike, Vitals before, std::int32_t block_bp) noexcept {
    const StrikeResult invalid{HitStatus::InvalidInput, 0, 0, 0, before, false, false};
    if (strike.parts.empty() || strike.parts.size() > max_damage_parts ||
        before.hp < 0 || before.shield < 0 || block_bp < 0 || block_bp > full_bp)
        return invalid;

    // 总和再乘格挡剩余比例的上界为 max_damage_parts × INT32_MAX × max_critical_bp。
    static_assert(max_damage_parts <= INT64_MAX / INT32_MAX / max_critical_bp);
    std::int64_t total = 0;
    for (const auto& part : strike.parts) {
        // 先检查原始防御和穿透。攻击、倍率及抗性沿用单次命中的校验与取整。
        if (part.defense < 0 || part.penetration < 0) return invalid;
        const auto defense = std::max<std::int32_t>(0, part.defense - part.penetration);
        const auto hit = resolve_hit(part.attack, defense, strike.critical, strike.critical_bp,
                                     part.resistance_bp, before.hp);
        if (hit.status != HitStatus::Success) return invalid;
        total += hit.damage;
    }

    const auto damage = total * (full_bp - block_bp) / full_bp;
    if (before.hp == 0) return {HitStatus::Success, damage, 0, 0, before, false, false};

    const auto absorbed = static_cast<std::int32_t>(std::min<std::int64_t>(before.shield, damage));
    const auto applied = static_cast<std::int32_t>(std::min<std::int64_t>(before.hp, damage - absorbed));
    return {HitStatus::Success, damage, absorbed, applied,
            {before.hp - applied, before.shield - absorbed},
            before.shield > 0 && absorbed == before.shield, applied == before.hp};
}

} // namespace gametools::combat
