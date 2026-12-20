#pragma once
#include <gametools/combat/damage.hpp>
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::combat {

inline constexpr std::size_t max_damage_parts = 16;

// 各分量独立扣防、计算暴击和抗性。固定穿透只抵消本项防御。
struct DamagePart {
    std::int32_t attack = 0;
    std::int32_t defense = 0;
    std::int32_t penetration = 0;
    std::int32_t resistance_bp = 0;
};

struct Strike {
    std::span<const DamagePart> parts;
    bool critical = false;
    std::int32_t critical_bp = full_bp;
};

struct Vitals {
    std::int32_t hp = 0;
    std::int32_t shield = 0;

    bool operator==(const Vitals&) const = default;
};

struct StrikeResult {
    HitStatus status;
    std::int64_t damage; // 整击格挡后、护盾吸收前的理论伤害。
    std::int32_t absorbed;
    std::int32_t applied;
    Vitals after;
    bool shield_broken_now;
    bool downed_now;

    bool operator==(const StrikeResult&) const = default;
};

// 每击 1 至 max_damage_parts 项。非负数值，抗性和格挡在 [0, full_bp]，
// 暴击倍率在 [full_bp, max_critical_bp]。整击拒绝时保留原状态。
// 已倒地目标仍计算理论伤害，不再扣盾或扣血。
[[nodiscard]] StrikeResult resolve_strike(Strike strike, Vitals before,
                                          std::int32_t block_bp = 0) noexcept;

} // namespace gametools::combat
