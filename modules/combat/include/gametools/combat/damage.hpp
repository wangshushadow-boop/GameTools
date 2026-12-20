#pragma once
#include <cstdint>

namespace gametools::combat {

// 基点单位与输入上限，供规则和调用方的参数校验共用。
inline constexpr std::int32_t full_bp = 10000;
inline constexpr std::int32_t max_critical_bp = 10 * full_bp;

enum class HitStatus { Success, InvalidInput };

struct HitResult {
    HitStatus status;
    std::int64_t damage;
    std::int32_t applied;
    std::int32_t hp_after;
    bool downed_now;
};

// 攻防与生命非负，暴击倍率 10000 至 100000 基点，减免 0 至 10000 基点。
// 理论伤害与实际扣减分开返回。只有从正生命降到零才触发本次倒地。
[[nodiscard]] HitResult resolve_hit(std::int32_t attack, std::int32_t defense, bool critical,
                                    std::int32_t critical_bp, std::int32_t resistance_bp,
                                    std::int32_t hp) noexcept;

} // namespace gametools::combat
