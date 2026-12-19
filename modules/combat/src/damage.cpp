#include <gametools/combat/damage.hpp>
#include <algorithm>

namespace gametools::combat {

HitResult resolve_hit(std::int32_t attack, std::int32_t defense, bool critical,
                      std::int32_t critical_bp, std::int32_t resistance_bp, std::int32_t hp) noexcept {
    if (attack < 0 || defense < 0 || hp < 0 || critical_bp < full_bp || critical_bp > max_critical_bp ||
        resistance_bp < 0 || resistance_bp > full_bp)
        return {HitStatus::InvalidInput, 0, 0, hp, false};

    // 两次乘积均不超过 INT32_MAX × 100000，必须在各自的步骤取整。
    const auto base = std::max<std::int64_t>(attack - defense, 0);
    const auto amplified = base * (critical ? critical_bp : full_bp) / full_bp;
    const auto damage = amplified * (full_bp - resistance_bp) / full_bp;
    const auto applied = static_cast<std::int32_t>(std::min<std::int64_t>(hp, damage));
    return {HitStatus::Success, damage, applied, hp - applied, hp > 0 && applied == hp};
}

} // namespace gametools::combat
