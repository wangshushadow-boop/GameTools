#include <gametools/combat/contact.hpp>
#include <gametools/combat/heal.hpp>
#include <gametools/combat/hit_window.hpp>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>

namespace {
using namespace gametools::combat;

// 独立按商和余数缩放，避免与被测实现共用乘法及取整路径。
std::int64_t scale(std::int64_t value, int bp) {
    return value / 10000 * bp + value % 10000 * bp / 10000;
}

StrikeResult reference(Strike strike, Vitals before, int block) {
    std::int64_t sum = 0;
    for (auto part : strike.parts) {
        auto base = std::clamp<std::int64_t>(std::int64_t{part.attack} + part.penetration - part.defense,
                                             0, part.attack);
        if (strike.critical) base = scale(base, strike.critical_bp);
        sum += scale(base, 10000 - part.resistance_bp);
    }
    // 先求剩余生命与盾的总量，回填时生命优先。
    const auto damage = scale(sum, 10000 - block);
    const auto pool = std::int64_t{before.hp} + before.shield;
    const auto left = before.hp ? std::max<std::int64_t>(pool - damage, 0) : pool;
    const auto hp = static_cast<std::int32_t>(std::min<std::int64_t>(before.hp, left));
    const auto shield = static_cast<std::int32_t>(left - hp);
    return {HitStatus::Success, damage, before.shield - shield, before.hp - hp, {hp, shield},
            before.shield > 0 && !shield, before.hp > 0 && !hp};
}

void print_input(Strike strike, Vitals before) {
    std::cerr << " hp=" << before.hp << " shield=" << before.shield
              << " critical=" << strike.critical << " critical_bp=" << strike.critical_bp;
    for (auto p : strike.parts)
        std::cerr << " part={" << p.attack << ',' << p.defense << ',' << p.penetration
                  << ',' << p.resistance_bp << '}';
    std::cerr << '\n';
}

void strikes() {
    int count = 0, legacy = 0;
    auto test = [&](Strike strike, Vitals v, int block, bool valid = true) {
        const auto expected = valid ? reference(strike, v, block)
                                    : StrikeResult{HitStatus::InvalidInput, 0, 0, 0, v, false, false};
        bool match = resolve_strike(strike, v, block) == expected;
        if (strike.parts.size() == 1 && !strike.parts[0].penetration && !block && !v.shield) {
            const auto p = strike.parts[0];
            const auto old = resolve_hit(p.attack, p.defense, strike.critical, strike.critical_bp,
                                         p.resistance_bp, v.hp);
            match = match && old.status == expected.status && old.damage == expected.damage &&
                    old.applied == expected.applied && old.hp_after == expected.after.hp &&
                    old.downed_now == expected.downed_now;
            ++legacy;
        }
        if (!match) {
            std::cerr << "F1 #" << count << " block_bp=" << block;
            print_input(strike, v);
            std::exit(EXIT_FAILURE);
        }
        ++count;
    };

    for (int a = 0; a <= 4; ++a)
    for (int d = 0; d <= 4; ++d)
    for (int p = 0; p <= 4; ++p)
    for (bool critical : {false, true})
    for (int multiplier : {10000, 15000})
    for (int resist : {0, 2500, 10000})
    for (int block : {0, 5000, 10000})
    for (int hp = 0; hp <= 3; ++hp)
    for (int shield = 0; shield <= 3; ++shield) {
        const DamagePart parts[]{{a, d, p, resist}};
        test({parts, critical, multiplier}, {hp, shield}, block);
    }
    const int grid = count;
    DamagePart pair[]{{100, 20, 5, 2500}, {10}};
    test({pair, true, 15000}, {60, 30}, 0);
    std::swap(pair[0], pair[1]);
    test({pair, true, 15000}, {60, 30}, 0);
    std::array<DamagePart, 16> limit;
    limit.fill({INT32_MAX});
    test({limit, true, 100000}, {INT32_MAX, INT32_MAX}, 0);
    limit.back().penetration = -1;
    test({limit}, {3, 2}, 10000, false);
    std::cout << "F1 grid=" << grid << " legacy=" << legacy << " extra=" << count - grid << '\n';
    if (grid != 72000 || legacy != 1200) std::exit(EXIT_FAILURE);
}

void healing() {
    int count = 0;
    auto test = [&](int hp, int cap, int amount) {
        const bool valid = cap > 0 && hp >= 0 && hp <= cap && amount >= 0;
        const auto healed = std::min<std::int64_t>(cap, std::int64_t{hp} + amount);
        const int after = valid && hp ? static_cast<int>(healed) : hp;
        const HealResult expected{valid ? HitStatus::Success : HitStatus::InvalidInput, after - hp, after};
        if (resolve_heal(hp, cap, amount) != expected) {
            std::cerr << "F2 #" << count << " hp=" << hp << " max_hp=" << cap << " amount=" << amount << '\n';
            std::exit(EXIT_FAILURE);
        }
        ++count;
    };
    for (int cap = 1; cap <= 8; ++cap)
    for (int hp = 0; hp <= cap; ++hp)
    for (int amount = 0; amount <= 10; ++amount) test(hp, cap, amount);
    const int grid = count;
    test(1, INT32_MAX, INT32_MAX);
    test(-1, 8, 2);
    test(9, 8, 1);
    test(0, 0, 1);
    test(8, 8, -1);
    std::cout << "F2 grid=" << grid << " extra=" << count - grid << '\n';
    if (grid != 484) std::exit(EXIT_FAILURE);
}

void windows() {
    int tables = 0, steps = 0, short_buffers = 0;
    std::array<HitSlice, 3> sentinel;
    sentinel.fill({UINT32_MAX, -1, -1});
    auto verify = [&](std::span<const HitWindow> track, int from, int to, std::size_t capacity,
                      WindowStatus status, std::size_t count, const auto& expected) {
        auto out = sentinel;
        const auto result = collect_hit_slices(track, 8, from, to, std::span{out}.first(capacity));
        if (result.status == status && result.count == count && out == expected) return;
        std::cerr << "F3 table=" << tables << " step=" << steps << " from=" << from << " to=" << to
                  << " capacity=" << capacity;
        for (auto w : track) std::cerr << " window=[" << w.begin_ms << ',' << w.end_ms << ')';
        std::cerr << '\n';
        std::exit(EXIT_FAILURE);
    };
    auto table = [&](std::span<const HitWindow> track) {
        // 每个整数毫秒只属于一段。穷举所有步长和切点，按原段号合并相邻毫秒。
        for (int from = 0; from <= 8; ++from)
        for (int to = from; to <= 8; ++to) {
            auto expected = sentinel;
            std::size_t count = 0;
            for (int t = from; t < to; ++t) {
                for (std::uint32_t i = 0; i < track.size(); ++i) {
                    if (t < track[i].begin_ms || t >= track[i].end_ms) continue;
                    if (count && expected[count - 1].segment == i) ++expected[count - 1].end_ms;
                    else expected[count++] = {i, t, t + 1};
                }
            }
            verify(track, from, to, expected.size(), WindowStatus::Success, count, expected);
            if (count) {
                verify(track, from, to, count - 1, WindowStatus::BufferTooSmall, count, sentinel);
                ++short_buffers;
            }
            ++steps;
        }
        ++tables;
    };
    table({});
    for (int a = 0; a < 8; ++a)
    for (int b = a + 1; b <= 8; ++b) {
        HitWindow pair[]{{a, b}, {}};
        table(std::span{pair}.first(1));
        for (int c = b; c < 8; ++c)
        for (int d = c + 1; d <= 8; ++d) {
            pair[1] = {c, d};
            table(pair);
        }
    }
    const HitWindow overlap[]{{0, 3}, {2, 4}};
    verify(overlap, 0, 8, 0, WindowStatus::InvalidInput, 0, sentinel);
    verify(overlap, 1, 1, 3, WindowStatus::InvalidInput, 0, sentinel);
    verify({}, 2, 1, 3, WindowStatus::InvalidInput, 0, sentinel);
    std::cout << "F3 tables=" << tables << " steps=" << steps << " short_buffers=" << short_buffers
              << " invalid=3\n";
    if (tables != 247 || steps != 11115 || short_buffers != 7050) std::exit(EXIT_FAILURE);
}

ContactResult expected_contact(Strike strike, Vitals v, Defense d, Impact i) {
    using enum DefenseOutcome;
    // 从低到高覆盖防御结果，再独立计算资源与主反应。
    auto outcome = Hit;
    if (d.in_arc && d.blocking && i.blockable)
        outcome = d.stamina >= i.block_cost ? Blocked : GuardBroken;
    if (d.in_arc && d.parrying && i.parryable) outcome = Parried;
    if (d.evading) outcome = Evaded;
    if (!v.hp) outcome = Inactive;
    const bool avoided = outcome == Evaded || outcome == Parried;
    const int block = avoided ? 10000 : (outcome == Blocked ? i.block_bp : 0);
    const auto hit = reference(strike, v, block);
    const int stamina = outcome == GuardBroken ? 0 : d.stamina - (outcome == Blocked ? i.block_cost : 0);
    const bool impact = outcome == Hit || outcome == GuardBroken;
    const int poise = impact ? std::max(0, d.poise - i.poise_damage) : d.poise;
    const bool broken = d.poise > 0 && !poise;
    auto reaction = broken || outcome == GuardBroken ? Reaction::Stagger : Reaction::None;
    if (hit.downed_now) reaction = Reaction::Down;
    return {hit, outcome, reaction, stamina, poise, broken};
}

void contacts() {
    int count = 0;
    DamagePart mixed[]{{100, 20, 5, 2500}, {10}};
    const Strike strike{mixed, true, 15000};
    auto test = [&](Vitals v, Defense d, Impact i, bool valid = true) {
        const ContactResult rejected{{HitStatus::InvalidInput, 0, 0, 0, v, false, false},
                                     DefenseOutcome::Inactive, Reaction::None, d.stamina, d.poise, false};
        const auto expected = valid ? expected_contact(strike, v, d, i) : rejected;
        const auto actual = resolve_contact(strike, v, d, i);
        if (actual != expected) {
            std::cerr << "F4 #" << count << " defense={" << d.evading << ',' << d.in_arc << ','
                      << d.parrying << ',' << d.blocking << ',' << d.stamina << ',' << d.poise
                      << "} impact={" << i.parryable << ',' << i.blockable << ',' << i.block_cost
                      << ',' << i.block_bp << ',' << i.poise_damage << '}';
            print_input(strike, v);
            std::exit(EXIT_FAILURE);
        }
        ++count;
    };
    for (unsigned bits = 0; bits < 64; ++bits)
    for (int stamina : {9, 10, 11})
    for (int poise : {0, 5, 6, 7})
    for (int hp : {0, 60, 100})
    for (int shield : {0, 30, 120}) {
        auto bit = [bits](unsigned n) { return (bits & (1u << n)) != 0; };
        test({hp, shield}, {bit(0), bit(1), bit(2), bit(3), stamina, poise},
             {bit(4), bit(5), 10, 5000, 6});
    }
    const int grid = count;
    const Defense evade{true, true, true, true, 10, 6};
    test({60, 30}, {false, true, false, true, 0, 6}, {true, true, 0, 5000, 6});
    test({60, 30}, evade, {true, true, 10, 10001, 6}, false);
    test({0, 30}, evade, {true, true, 10, 5000, -1}, false);
    test({60, 30}, {}, {false, false, -1, 5000, 6}, false);
    test({60, 30}, {true, false, false, false, -1, 6}, {}, false);
    test({60, 30}, {true, false, false, false, 10, -1}, {}, false);
    mixed[1].defense = -1;
    test({60, 30}, evade, {true, true, 10, 5000, 6}, false);
    std::cout << "F4 grid=" << grid << " extra=" << count - grid << '\n';
    if (grid != 6912) std::exit(EXIT_FAILURE);
}
} // namespace

int main() {
    strikes();
    healing();
    windows();
    contacts();
}
