#pragma once
#include <gametools/combat/damage.hpp>

namespace gametools::combat {

struct HealResult {
    HitStatus status;
    std::int32_t restored;
    std::int32_t hp_after;

    bool operator==(const HealResult&) const = default;
};

// 上限为正，生命在 [0, max_hp] 内，治疗量非负。倒地时治疗不会复活。
// 非法输入返回 InvalidInput 和原生命，实际恢复量为零。
[[nodiscard]] HealResult resolve_heal(std::int32_t hp, std::int32_t max_hp,
                                      std::int32_t amount) noexcept;

} // namespace gametools::combat
