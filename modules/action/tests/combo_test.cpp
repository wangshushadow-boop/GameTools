#include <gametools/action/combo.hpp>

int main() {
    using namespace gametools::action;
    using enum ChargeStage;
    const auto stage = [](std::int64_t ms) { return charge_stage(ms, 200, 600, 1200); };
    const auto power = [](std::int64_t ms) { return charged_power(ms, 1200, 30, 40); };
    if (stage(-1) != Tap || stage(199) != Tap || stage(200) != Light || stage(599) != Light ||
        stage(600) != Heavy || stage(1199) != Heavy || stage(1200) != Full || stage(INT64_MAX) != Full) return 1;
    if (power(-1) != 30 || power(39) != 30 || power(40) != 31 ||
        power(1199) != 59 || power(1200) != 60 || power(INT64_MAX) != 60) return 2;
    if (charge_stage(1000, 0, 100, 200) != Tap || charge_stage(1000, 10, 10, 20) != Tap ||
        charge_stage(1000, 10, 20, 20) != Tap || charged_power(20, 10, 30, 0) != 0 ||
        charged_power(20, 0, 30, 1) != 0 || charged_power(20, 10, -1, 1) != 0 ||
        charged_power(INT64_MAX, INT32_MAX, 1, 1) != INT32_MAX) return 3;

    // 可以在收招前接续，也能在收招后、截止前继续上一段。
    constexpr ComboWindow first{1000, 450, 300, 580, 1, 3};
    const auto early = plan_combo(first, 1080);
    if (!early.has_window || early.ready_ms != 1300 || early.next_step != 1 || early.expires_at(1080, 220) != 1520 ||
        plan_combo(first, 1299).next_step != 1 || plan_combo(first, 1300).next_step != 2 ||
        plan_combo(first, 1579).next_step != 2 || plan_combo(first, 1580).next_step != 1) return 4;
    const auto late = plan_combo(first, 1650);
    if (late.has_window || late.ready_ms != 1450 || late.expires_at(1650, 220) != 1870 ||
        !plan_combo(first, 1450).has_window || plan_combo(first, 1580).has_window) return 5;

    // 终结段或切换招式必须完整收招。缓存执行时重新检查窗口，等待时间不计入蓄力。
    constexpr ComboWindow last{1000, 450, 300, 580, 3, 3};
    constexpr ComboWindow changed{1000, 450, 300, 580, 0, 3};
    if (plan_combo(last, 1300).has_window || plan_combo(last, 1300).ready_ms != 1450 ||
        plan_combo(last, 1450).next_step != 1 ||
        plan_combo(changed, 1300).ready_ms != 1450 || plan_combo(changed, 1450).next_step != 1) return 6;
    constexpr ComboWindow heavy{1000, 650, 360, 780, 3, 4};
    constexpr auto held = 1200 - 1000;
    const auto queued = plan_combo(heavy, 1200);
    if (queued.ready_ms != 1360 || queued.expires_at(1200, 500) != 1860 ||
        plan_combo(heavy, queued.ready_ms).next_step != 4 || plan_combo(heavy, 1780).next_step != 1 ||
        stage(held) != Light || power(held) != 35) return 7;

    if (plan_combo({0, 450, 350, 350, 1, 3}, 100).ready_ms != 450 ||
        plan_combo({0, 450, -1, 350, 1, 3}, 100).next_step != 1 ||
        plan_combo({0, 450, 451, 500, 1, 3}, 480).next_step != 1) return 8;
    const auto limit = plan_combo({INT64_MAX - 40, 450, 300, 580, 1, 3}, INT64_MAX - 1);
    if (limit.ready_ms != INT64_MAX || limit.expires_at(INT64_MAX - 1, 220) != INT64_MAX ||
        ComboPlan{}.expires_at(INT64_MAX - 1, 220) != INT64_MAX) return 9;
    return 0;
}
