#include <gametools/combat/contact.hpp>
#include <gametools/combat/hit_window.hpp>
#include <algorithm>
#include <charconv>
#include <iostream>
#include <string_view>

namespace {
using namespace gametools::combat;

// 示例侧的参数表同时供输入校验、帮助和回放使用。单位为整数点数、基点、毫秒。
// 这个单击例子让攻击与防御共用一个时间原点，游戏中应分别换算动作进度。
struct Parameter {
    std::string_view name;
    std::int32_t& value;
    std::int32_t low = 0, high = INT32_MAX;
};

bool set(std::span<Parameter> parameters, std::string_view argument) {
    const auto pos = argument.find('=');
    if (pos == argument.npos) return false;
    const auto it = std::ranges::find(parameters, argument.substr(0, pos), &Parameter::name);
    if (it == parameters.end()) return false;
    const auto text = argument.substr(pos + 1);
    std::int32_t value;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value < it->low || value > it->high) return false;
    it->value = value;
    return true;
}
} // namespace

int main(int argc, char** argv) {
    DamagePart part{100, 20, 0, 2500};
    std::int32_t critical = 1, critical_bp = 15000;
    Vitals before{60, 30};
    Defense defense{.stamina = 10, .poise = 6};
    Impact impact{.block_cost = 10, .block_bp = 5000, .poise_damage = 6};
    std::int32_t duration = 300, begin = 100, end = 160, contact = 130;
    std::int32_t guard_begin = 40, guard_end = 250, parry_ms = 80;
    std::int32_t evade = 0, in_arc = 1, parryable = 1, blockable = 1;
    Parameter parameters[]{
        {"attack", part.attack}, {"defense", part.defense}, {"penetration", part.penetration},
        {"resistance_bp", part.resistance_bp, 0, full_bp}, {"critical", critical, 0, 1},
        {"critical_bp", critical_bp, full_bp, max_critical_bp}, {"hp", before.hp}, {"shield", before.shield},
        {"stamina", defense.stamina}, {"poise", defense.poise}, {"block_cost", impact.block_cost},
        {"block_bp", impact.block_bp, 0, full_bp}, {"poise_damage", impact.poise_damage},
        {"duration_ms", duration, 1}, {"begin_ms", begin}, {"end_ms", end}, {"contact_ms", contact},
        {"guard_begin_ms", guard_begin}, {"guard_end_ms", guard_end}, {"parry_ms", parry_ms},
        {"evade", evade, 0, 1}, {"in_arc", in_arc, 0, 1}, {"parryable", parryable, 0, 1},
        {"blockable", blockable, 0, 1}
    };
    for (int i = 1; i < argc; ++i) {
        if (std::string_view{argv[i]} == "--help") {
            std::cout << "combat_preview [name=value ...]\n";
            for (const auto& p : parameters)
                std::cout << p.name << '=' << p.value << " [" << p.low << ", " << p.high << "]\n";
            return 0;
        }
        if (!set(parameters, argv[i])) {
            std::cerr << "无效参数 " << argv[i] << "，使用 --help 查看范围\n";
            return 1;
        }
    }

    const HitWindow window[]{{begin, end}};
    HitSlice slice[1];
    const auto active = collect_hit_slices(window, duration, contact, std::int64_t{contact} + 1, slice);
    if (active.status != WindowStatus::Success || guard_begin > guard_end || parry_ms > guard_end - guard_begin) {
        std::cerr << "请检查攻击段、接触时刻和招架时长是否在对应区间内\n";
        return 1;
    }
    for (const auto& p : parameters) std::cout << p.name << '=' << p.value << ' ';
    std::cout << '\n';
    if (!active.count) {
        std::cout << "outcome=Miss\n";
        return 0;
    }
    defense.evading = evade != 0;
    defense.in_arc = in_arc != 0;
    defense.blocking = guard_begin <= contact && contact < guard_end;
    defense.parrying = defense.blocking && contact - guard_begin < parry_ms;
    impact.parryable = parryable != 0;
    impact.blockable = blockable != 0;

    const Strike strike{std::span{&part, 1}, critical != 0, critical_bp};
    const auto result = resolve_contact(strike, before, defense, impact);
    const auto& hit = result.hit;
    if (hit.status != HitStatus::Success) return 1;
    constexpr const char* outcomes[]{"Inactive", "Evaded", "Parried", "Blocked", "GuardBroken", "Hit"};
    constexpr const char* reactions[]{"None", "Stagger", "Down"};
    std::cout << "outcome=" << outcomes[static_cast<int>(result.outcome)]
              << " reaction=" << reactions[static_cast<int>(result.reaction)]
              << " damage=" << hit.damage << " absorbed=" << hit.absorbed << " applied=" << hit.applied
              << " hp_after=" << hit.after.hp << " shield_after=" << hit.after.shield
              << " stamina_after=" << result.stamina_after << " poise_after=" << result.poise_after
              << " shield_broken_now=" << hit.shield_broken_now << " poise_broken_now=" << result.poise_broken_now
              << " downed_now=" << hit.downed_now << '\n';
}
