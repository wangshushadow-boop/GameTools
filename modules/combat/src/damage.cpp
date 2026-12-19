#include <gametools/combat/damage.hpp>
#include <algorithm>

namespace gametools::combat {

HitResult resolve_hit(std::int32_t attack, std::int32_t defense, bool critical,
                      std::int32_t critical_bp, std::int32_t resistance_bp, std::int32_t hp) noexcept {
    if (attack < 0 || defense < 0 || hp < 0 || critical_bp < 10000 || critical_bp > 100000 ||
        resistance_bp < 0 || resistance_bp > 10000)
        return {HitStatus::InvalidInput, 0, 0, hp, false};

    // 两次乘积均不超过 INT32_MAX × 100000，必须在各自的步骤取整。
    const auto base = std::max<std::int64_t>(attack - defense, 0);
    const auto amplified = base * (critical ? critical_bp : 10000) / 10000;
    const auto damage = amplified * (10000 - resistance_bp) / 10000;
    const auto applied = static_cast<std::int32_t>(std::min<std::int64_t>(hp, damage));
    return {HitStatus::Success, damage, applied, hp - applied, hp > 0 && applied == hp};
}

} // namespace gametools::combat
