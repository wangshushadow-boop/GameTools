#include <gametools/combat/strike.hpp>
#include <array>
#include <cstdlib>
#include <iostream>

namespace {
using namespace gametools::combat;

void check(const char* name, Strike strike, Vitals before, StrikeResult expected,
           std::int32_t block_bp = 0) {
    const auto hit = resolve_strike(strike, before, block_bp);
    if (hit == expected && hit == resolve_strike(strike, before, block_bp) &&
        std::int64_t{hit.absorbed} + hit.applied <= hit.damage) return;
    std::cerr << name << "，状态 " << static_cast<int>(hit.status) << " 伤害 " << hit.damage
              << " 吸收 " << hit.absorbed << " 扣血 " << hit.applied << " 剩血 " << hit.after.hp
              << " 剩盾 " << hit.after.shield << " 破盾 " << hit.shield_broken_now
              << " 倒地 " << hit.downed_now << '\n';
    std::exit(EXIT_FAILURE);
}

void reject(const char* name, Strike strike, Vitals before = {60, 30}, std::int32_t block_bp = 0) {
    check(name, strike, before, {HitStatus::InvalidInput, 0, 0, 0, before, false, false}, block_bp);
}
} // namespace

int main() {
    constexpr auto ok = HitStatus::Success;
    const DamagePart single[]{{100, 20, 0, 2500}};
    check("单项暴击", {single, true, 15000}, {60}, {ok, 90, 0, 60, {}, false, true});
    check("已倒地不重复击倒", {single, true, 15000}, {0}, {ok, 90, 0, 0, {}, false, false});
    check("恰好击倒", {single, true, 15000}, {90}, {ok, 90, 0, 90, {}, false, true});
    check("命中后存活", {single, true, 15000}, {100}, {ok, 90, 0, 90, {10}, false, false});
    const DamagePart defended[]{{100, 101}};
    check("防御高于攻击", {defended}, {50}, {ok, 0, 0, 0, {50}, false, false});
    const DamagePart rounded[]{{3, 0, 0, 3000}};
    check("暴击和抗性逐次取整", {rounded, true, 15000}, {100}, {ok, 2, 0, 2, {98}, false, false});

    const DamagePart mixed[]{{100, 20, 5, 2500}, {10}};
    const DamagePart reversed[]{mixed[1], mixed[0]};
    const StrikeResult lethal{ok, 110, 30, 60, {}, true, true};
    check("同时破盾倒地", {mixed, true, 15000}, {60, 30}, lethal);
    check("反序混合命中", {reversed, true, 15000}, {60, 30}, lethal);
    check("已倒地仍有护盾", {mixed, true, 15000}, {0, 30}, {ok, 110, 0, 0, {0, 30}, false, false});
    check("完全格挡", {mixed, true, 15000}, {60, 30}, {ok, 0, 0, 0, {60, 30}, false, false}, full_bp);
    const DamagePart tiny[]{{1}, {1}};
    check("先合计再格挡", {tiny}, {100}, {ok, 1, 0, 1, {99}, false, false}, 5000);
    const DamagePart repeated[]{{3, 2}, {3, 2}};
    check("相同分量分别扣防", {repeated}, {100, 5}, {ok, 2, 2, 0, {100, 3}, false, false});
    const DamagePart pierced[]{{8, 3, 9}};
    check("过量穿透恰好破盾", {pierced}, {1, 8}, {ok, 8, 8, 0, {1}, true, false});
    const DamagePart immune[]{{INT32_MAX, 0, INT32_MAX, full_bp}};
    check("全抗", {immune, true, max_critical_bp}, {1, 1}, {ok, 0, 0, 0, {1, 1}, false, false});

    std::array<DamagePart, max_damage_parts + 1> maximum;
    maximum.fill({INT32_MAX});
    auto limit = std::span{maximum}.first(max_damage_parts);
    check("单项最大暴击", {limit.first(1), true, max_critical_bp}, {INT32_MAX},
          {ok, 10LL * INT32_MAX, 0, INT32_MAX, {}, false, true});
    check("最大分量与最大倍率", {limit, true, max_critical_bp}, {INT32_MAX, INT32_MAX},
          {ok, 343597383520LL, INT32_MAX, INT32_MAX, {}, true, true});
    reject("超出分量上限", {maximum});
    reject("空分量", {});
    reject("负生命", {mixed}, {-1, 30});
    reject("负护盾", {mixed}, {60, -1});
    reject("未暴击也检查倍率下限", {mixed, false, full_bp - 1});
    reject("未暴击也检查倍率上限", {mixed, false, max_critical_bp + 1});
    reject("格挡为负", {mixed}, {60, 30}, -1);
    reject("格挡超限", {mixed}, {60, 30}, full_bp + 1);

    // 即使首项已足以击倒目标，也要完整校验末项。
    limit.back() = {1, INT32_MAX, -1};
    reject("末项负穿透", {limit});
    limit.back() = {1, INT32_MIN, 1};
    reject("负防御不能被穿透掩盖", {limit});
    limit.back() = {-1};
    reject("格挡全免仍校验攻击", {limit}, {60, 30}, full_bp);
    limit.back() = {1, 0, 0, -1};
    reject("末项负抗性", {limit});
    limit.back() = {1, 0, 0, full_bp + 1};
    reject("零生命仍检查抗性", {limit}, {0, 30});
}
