#pragma once
#include <gametools/combat/strike.hpp>

namespace gametools::combat {

// 接触时刻的目标快照。游戏根据本次攻击的方向与时序判断各窗口是否生效。
struct Defense {
    bool evading = false;
    bool in_arc = false;
    bool parrying = false;
    bool blocking = false;
    std::int32_t stamina = 0;
    std::int32_t poise = 0;
};

// 本次冲击的参数。成本与削韧量非负，格挡减免在 [0, full_bp]。
struct Impact {
    bool parryable = false;
    bool blockable = false;
    std::int32_t block_cost = 0;
    std::int32_t block_bp = 0;
    std::int32_t poise_damage = 0;
};

enum class DefenseOutcome { Inactive, Evaded, Parried, Blocked, GuardBroken, Hit };
enum class Reaction { None, Stagger, Down };

struct ContactResult {
    StrikeResult hit;
    DefenseOutcome outcome;
    Reaction reaction;
    std::int32_t stamina_after;
    std::int32_t poise_after;
    bool poise_broken_now;

    bool operator==(const ContactResult&) const = default;
};

// 已包含整击结算。先检查 hit.status。失败时保留全部资源，不触发反应。
// 闪避优先于招架和格挡。格挡失败耗尽体力，破防或首次失衡触发硬直，倒地优先。
[[nodiscard]] ContactResult resolve_contact(Strike strike, Vitals before, Defense defense,
                                            Impact impact) noexcept;

} // namespace gametools::combat
