#include <gametools/combat/heal.hpp>
#include <algorithm>

namespace gametools::combat {

HealResult resolve_heal(std::int32_t hp, std::int32_t max_hp, std::int32_t amount) noexcept {
    if (max_hp <= 0 || hp < 0 || hp > max_hp || amount < 0)
        return {HitStatus::InvalidInput, 0, hp};

    // 先按缺失生命限幅，避免直接相加溢出。
    const auto restored = hp == 0 ? 0 : std::min(amount, max_hp - hp);
    return {HitStatus::Success, restored, hp + restored};
}

} // namespace gametools::combat
