#include <gametools/combat/heal.hpp>

int main() {
    using namespace gametools::combat;
    using enum HitStatus;

    const auto preview = resolve_heal(95, 100, 20);
    if (preview != HealResult{Success, 5, 100} || resolve_heal(95, 100, 20) != preview) return 1;
    if (resolve_heal(40, 100, 20) != HealResult{Success, 20, 60}) return 2;
    if (resolve_heal(40, 100, 60) != HealResult{Success, 60, 100}) return 3;
    if (resolve_heal(0, 100, 20) != HealResult{Success, 0, 0}) return 4;
    if (resolve_heal(1, 1, INT32_MAX) != HealResult{Success, 0, 1}) return 5;
    if (resolve_heal(40, 100, 0) != HealResult{Success, 0, 40}) return 6;
    if (resolve_heal(1, INT32_MAX, INT32_MAX) != HealResult{Success, INT32_MAX - 1, INT32_MAX}) return 7;

    // 拒绝时原样保留超界生命。倒地、满血和零治疗也不能绕过校验。
    if (resolve_heal(0, 0, 0) != HealResult{InvalidInput, 0, 0}) return 8;
    if (resolve_heal(1, INT32_MIN, 20) != HealResult{InvalidInput, 0, 1}) return 9;
    if (resolve_heal(INT32_MIN, 100, 20) != HealResult{InvalidInput, 0, INT32_MIN}) return 10;
    if (resolve_heal(101, 100, 0) != HealResult{InvalidInput, 0, 101}) return 11;
    if (resolve_heal(0, 100, -1) != HealResult{InvalidInput, 0, 0}) return 12;
    if (resolve_heal(100, 100, INT32_MIN) != HealResult{InvalidInput, 0, 100}) return 13;
    if (resolve_heal(40, 100, -1) != HealResult{InvalidInput, 0, 40}) return 14;
    return 0;
}
