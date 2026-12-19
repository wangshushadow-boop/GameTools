#include <gametools/combat/damage.hpp>
#include <array>

int main() {
    using namespace gametools::combat;
    const auto preview = resolve_hit(100, 20, true, 15000, 2500, 60);
    const auto hit = resolve_hit(100, 20, true, 15000, 2500, 60);
    if (hit.status != HitStatus::Success || hit.damage != 90 || hit.applied != 60 ||
        hit.hp_after != 0 || !hit.downed_now) return 1;
    if (preview.status != hit.status || preview.damage != hit.damage || preview.applied != hit.applied ||
        preview.hp_after != hit.hp_after || preview.downed_now != hit.downed_now) return 2;
    const auto rounded = resolve_hit(3, 0, true, 15000, 3000, 8);
    if (rounded.damage != 2 || rounded.hp_after != 6 || rounded.downed_now) return 3;
    const auto maximum = resolve_hit(INT32_MAX, 0, true, 100000, 0, INT32_MAX);
    if (maximum.damage != 10LL * INT32_MAX || maximum.applied != INT32_MAX || !maximum.downed_now) return 4;
    const auto down = resolve_hit(100, 20, false, 15000, 0, 0);
    if (down.downed_now || down.damage != 80 || down.applied != 0 || down.hp_after != 0) return 5;
    for (const auto zero : std::array{resolve_hit(100, 101, false, 10000, 0, 50),
                                     resolve_hit(100, 0, true, 15000, 10000, 50)}) {
        if (zero.status != HitStatus::Success || zero.applied || zero.damage || zero.downed_now ||
            zero.hp_after != 50) return 6;
    }
    for (const auto bad : std::array{resolve_hit(-1, 0, true, 10000, 0, 40),
                                    resolve_hit(1, -1, true, 10000, 0, 40),
                                    resolve_hit(1, 0, false, 9999, 0, 40),
                                    resolve_hit(1, 0, true, 100001, 0, 40),
                                    resolve_hit(1, 0, false, 10000, -1, 40),
                                    resolve_hit(1, 0, false, 10000, 10001, 40)}) {
        if (bad.status != HitStatus::InvalidInput || bad.damage || bad.applied || bad.downed_now ||
            bad.hp_after != 40) return 7;
    }
    if (resolve_hit(1, 0, false, 10000, 0, -1).status != HitStatus::InvalidInput) return 8;
    return 0;
}
