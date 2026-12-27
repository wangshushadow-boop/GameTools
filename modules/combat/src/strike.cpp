#include <gametools/combat/strike.hpp>
#include <algorithm>

namespace gametools::combat {

StrikeResult resolve_strike(Strike strike, Vitals before, std::int32_t block_bp) noexcept {
    const StrikeResult invalid{HitStatus::InvalidInput, 0, 0, 0, before, false, false};
    if (strike.parts.empty() || strike.parts.size() > max_damage_parts ||
        strike.critical_bp < full_bp || strike.critical_bp > max_critical_bp ||
        before.hp < 0 || before.shield < 0 || block_bp < 0 || block_bp > full_bp)
        return invalid;

    // 总和再乘格挡剩余比例的上界为 max_damage_parts × INT32_MAX × max_critical_bp。
    static_assert(max_damage_parts <= INT64_MAX / INT32_MAX / max_critical_bp);
    const auto multiplier = strike.critical ? strike.critical_bp : full_bp;
    std::int64_t total = 0;
    for (const auto& part : strike.parts) {
        if (part.attack < 0 || part.defense < 0 || part.penetration < 0 ||
            part.resistance_bp < 0 || part.resistance_bp > full_bp) return invalid;
        // 暴击和抗性分别向下取整，合计后才统一格挡、吸盾和扣血。
        const auto defense = std::max<std::int32_t>(0, part.defense - part.penetration);
        const auto base = std::max<std::int64_t>(0, part.attack - defense);
        const auto amplified = base * multiplier / full_bp;
        total += amplified * (full_bp - part.resistance_bp) / full_bp;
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
