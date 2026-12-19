#include <gametools/attributes/value.hpp>
#include <gametools/combat/damage.hpp>

int main() {
    using namespace gametools;
    using namespace attributes;
    const Modifier gear[]{{ModifierKind::Flat, 20}, {ModifierKind::RateBp, 2500}};
    for (int i = 0; i < 100; ++i) {
        for (bool worn : {true, false}) {
            // 每次从基础攻击重算，避免穿脱时重复叠加。
            auto attack = evaluate(100, worn ? std::span<const Modifier>{gear} : std::span<const Modifier>{}, 0, 200);
            if (attack.status != ValueStatus::Success) return 1;
            auto hit = combat::resolve_hit(attack.value, 20, false, 15000, 0, 100);
            if (hit.status != combat::HitStatus::Success || hit.damage != (worn ? 130 : 80)
                || hit.hp_after != (worn ? 0 : 20) || hit.downed_now != worn) return 2;
        }
    }
    return 0;
}
