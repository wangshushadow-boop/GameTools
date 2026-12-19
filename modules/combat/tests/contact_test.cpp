#include <gametools/combat/contact.hpp>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace gametools::combat;

void check(const char* label, Strike strike, Vitals before, Defense defense, Impact impact,
           ContactResult expected) {
    const auto result = resolve_contact(strike, before, defense, impact);
    if (result != expected || result != resolve_contact(strike, before, defense, impact)) {
        std::fprintf(stderr, "%s，实际生命 %d，护盾 %d，体力 %d，韧性 %d，防御 %d，反应 %d\n",
                     label, result.hit.after.hp, result.hit.after.shield, result.stamina_after,
                     result.poise_after, static_cast<int>(result.outcome), static_cast<int>(result.reaction));
        std::exit(1);
    }
}

void reject(Strike strike, Vitals before, Defense defense, Impact impact) {
    check("拒绝不得改变状态", strike, before, defense, impact,
          {{HitStatus::InvalidInput, 0, 0, 0, before, false, false},
           DefenseOutcome::Inactive, Reaction::None, defense.stamina, defense.poise, false});
}
} // namespace

int main() {
    using enum DefenseOutcome;
    using enum Reaction;
    constexpr auto ok = HitStatus::Success;
    constexpr DamagePart parts[]{{100, 20, 5, 2500}, {10}};
    const Strike strike{parts, true, 15000};
    constexpr Vitals target{60, 30};
    constexpr Defense guard{false, true, false, true, 10, 6};
    constexpr Impact impact{true, true, 10, 5000, 6};
    const StrikeResult avoided{ok, 0, 0, 0, target, false, false};
    const ContactResult blocked{{ok, 55, 30, 25, {35, 0}, true, false}, Blocked, None, 0, 6, false};
    check("体力恰够", strike, target, guard, impact, blocked);
    auto tired = guard;
    tired.stamina = 9;
    check("破防、破盾与失衡同时发生，优先倒地", strike, target, tired, impact,
          {{ok, 110, 30, 60, {}, true, true}, GuardBroken, Down, 0, 0, true});
    check("破防本身触发硬直", strike, {100, 120}, tired, {false, true, 10, 5000, 0},
          {{ok, 110, 110, 0, {100, 10}, false, false}, GuardBroken, Stagger, 0, 6, false});
    check("零成本全挡", strike, target, tired, {false, true, 0, full_bp, 6},
          {avoided, Blocked, None, 9, 6, false});

    auto parry = guard;
    parry.parrying = true;
    check("招架优先于格挡", strike, target, parry, impact, {avoided, Parried, None, 10, 6, false});
    check("不可招架仍可格挡", strike, target, parry, {false, true, 10, 5000, 6}, blocked);
    auto evade = parry;
    evade.evading = true;
    check("闪避优先", strike, target, evade, impact, {avoided, Evaded, None, 10, 6, false});
    check("倒地后没有重复反应", strike, {0, 30}, evade, impact,
          {{ok, 110, 0, 0, {0, 30}, false, false}, Inactive, None, 10, 6, false});

    auto back = parry;
    back.in_arc = false;
    const ContactResult stagger{{ok, 110, 30, 80, {20, 0}, true, false}, Hit, Stagger, 10, 0, true};
    check("背击", strike, {100, 30}, back, impact, stagger);
    check("无法防御的攻击", strike, {100, 30}, parry, {false, false, 10, 5000, 6}, stagger);
    check("护盾吸收仍削韧", strike, {60, 120}, {false, true, false, false, 10, 6}, impact,
          {{ok, 110, 110, 0, {60, 10}, false, false}, Hit, Stagger, 10, 0, true});
    const DamagePart chip[]{{1}};
    back.poise = 0;
    check("已失衡不重复触发", {chip}, stagger.hit.after, back, impact,
          {{ok, 1, 0, 1, {19, 0}, false, false}, Hit, None, 10, 0, false});

    // 改变手感参数而不改动参与者状态。预览不能消耗资源。
    check("降低成本与减免", strike, target, guard, {true, true, 3, 2500, 6},
          {{ok, 82, 30, 52, {8, 0}, true, false}, Blocked, None, 7, 6, false});
    check("重新预览原参数", strike, target, guard, impact, blocked);
    const DamagePart invalid[]{{20}, {-1}};
    reject({invalid}, target, guard, impact);
    reject({invalid}, target, evade, impact);
    reject({invalid}, {0, 1}, parry, impact);
    reject(strike, {-1, 30}, guard, impact);
    reject(strike, {0, -1}, guard, impact);
    reject(strike, target, {.stamina = -1}, impact);
    reject(strike, target, {.poise = -1}, impact);
    reject(strike, target, {}, {.block_cost = -1});
    reject(strike, target, evade, {.block_bp = -1});
    reject(strike, {0}, evade, {.block_bp = full_bp + 1});
    reject(strike, target, parry, {.poise_damage = -1});
}
