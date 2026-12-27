#include <gametools/combat/magazine.hpp>

int main() {
    using namespace gametools::combat;
    using enum MagazineAction;

    Magazine gun{2, 0, 5};
    if (gun.rounds() != 2 || gun.can_reload() || gun.auto_reload()) return 1;
    if (gun.use(true) != Blocked || gun != Magazine{2, 0, 5}) return 2;
    if (gun.use(false) != Fire || gun.rounds() != 1 || gun.auto_reload()) return 3;
    // 开始装填不扣备弹，取消后仍能打完最后一发。
    const auto before = gun;
    if (!gun.can_reload() || gun.use(true) != Reload || gun != before) return 4;
    if (gun.use(false) != Fire || gun.rounds() != 0 || !gun.auto_reload()) return 5;
    if (gun.use(false) != Reload || gun != Magazine{2, 2, 5}) return 6;
    if (gun.finish_reload() != 2 || gun != Magazine{2, 0, 3}) return 7;
    if (gun.finish_reload() != 0 || gun != Magazine{2, 0, 3}) return 8;

    // 完成时按最新备弹和缺口结算。没有备弹仍能发射已装入的子弹。
    gun = {4, 3, 5};
    if (gun.use(true) != Reload) return 9;
    gun.reserve = 1;
    if (gun.finish_reload() != 1 || gun != Magazine{4, 2, 0}) return 10;
    if (gun.can_reload() || gun.use(true) != Blocked || gun != Magazine{4, 2, 0}) return 11;
    if (gun.use(false) != Fire || gun.use(false) != Fire || gun.auto_reload()) return 12;
    if (gun.use(false) != Blocked || gun.finish_reload() != 0 || gun != Magazine{4, 4, 0}) return 13;

    // 缩容后原已用数可能大于容量，查询和开始装填均不截断它。
    gun = {2, 3, 1};
    if (gun.rounds() || !gun.auto_reload() || gun.use(false) != Reload || gun.spent != 3) return 14;
    gun.capacity = 255;
    if (gun.rounds() != 252) return 15;
    gun.capacity = 2;
    if (gun.finish_reload() != 1 || gun != Magazine{2, 1, 0}) return 16;
    gun = {2, 3, 0};
    if (gun.finish_reload() || gun != Magazine{2, 2, 0}) return 17;
    gun = {INT32_MAX, INT32_MAX - 1, INT32_MAX};
    if (gun.use(false) != Fire || gun.use(false) != Reload || gun.finish_reload() != INT32_MAX ||
        gun != Magazine{INT32_MAX, 0, 0}) return 18;

    constexpr Magazine invalid[] = {{0, 0, 1}, {INT32_MIN, 1, 1}, {5, INT32_MIN, 1}, {5, 1, -1}};
    for (const auto original : invalid) {
        auto copy = original;
        if (copy.can_reload() || copy.auto_reload() || copy.use(false) != Blocked || copy.use(true) != Blocked ||
            copy.finish_reload() || copy != original) return 19;
    }
    return 0;
}
