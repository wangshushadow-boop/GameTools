#include <gametools/combat/heal.hpp>
#include <gametools/combat/periodic.hpp>
#include <gametools/combat/strike.hpp>
#include <compare>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <utility>
#include <vector>

namespace {
using namespace gametools::combat;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

StrikeResult damage(Vitals target, std::int32_t amount) {
    const DamagePart parts[]{{amount}};
    const auto hit = resolve_strike({parts}, target);
    check(hit.status == HitStatus::Success, "伤害输入非法");
    return hit;
}

// 下方的事件表模拟游戏侧定时器。只跟踪同一来源对同一目标的一种效果。
struct Rule {
    std::int32_t duration_ms, interval_ms, max_stacks, per_stack;
    bool healing;
};

// 同刻先清理，再施加，最后结算周期事件。允许重复投递。
enum class Kind { Expire, Dispel, Apply, Tick };
struct Event {
    std::int64_t ms;
    Kind kind;
    int life = 1, instance = 0, tick = 0;
    auto operator<=>(const Event&) const = default;
};

using Changes = std::vector<std::pair<std::int64_t, std::int32_t>>;
struct Trial {
    Rule rule;
    Vitals target;
    std::int32_t max_hp;
    std::multiset<Event> due;
    Changes changes{};
    int life = 1, instance = 0, next_tick = 0, stacks = 0;
    std::int64_t end_ms = 0;

    void apply(std::int64_t ms) {
        if (!stacks) {
            ++instance;
            next_tick = 1;
            due.insert({ms + rule.interval_ms, Kind::Tick, life, instance, next_tick});
        }
        if (stacks < rule.max_stacks) ++stacks;
        end_ms = ms + rule.duration_ms;
        due.insert({end_ms, Kind::Expire, life, instance});
    }

    void advance(std::int64_t now_ms) {
        check(rule.duration_ms > 0 && rule.interval_ms > 0 && rule.max_stacks > 0 &&
              rule.per_stack >= 0 && rule.per_stack <= INT32_MAX / rule.max_stacks, "周期配置非法");
        while (!due.empty() && due.begin()->ms <= now_ms) {
            const auto event = *due.begin();
            due.erase(due.begin());
            if (event.life != life || !target.hp) continue;
            if (event.kind == Kind::Apply) {
                apply(event.ms);
                continue;
            }
            if (!stacks || event.instance != instance) continue;
            if (event.kind == Kind::Dispel || event.ms >= end_ms) {
                stacks = 0;
                continue;
            }
            // 刷新前的到期通知和已经结算的跳次都不生效。
            if (event.kind != Kind::Tick || event.tick != next_tick) continue;
            const auto before = target.hp;
            const auto amount = stacks * rule.per_stack;
            if (rule.healing) {
                const auto heal = resolve_heal(before, max_hp, amount);
                check(heal.status == HitStatus::Success, "周期治疗输入非法");
                target.hp = heal.hp_after;
            } else {
                target = damage(target, amount).after;
            }
            changes.emplace_back(event.ms, target.hp - before);
            if (target.hp)
                due.insert({event.ms + rule.interval_ms, Kind::Tick, life, instance, ++next_tick});
            else
                stacks = 0;
        }
    }
};

void test_periodic() {
    using enum Kind;
    constexpr Rule burn{3000, 1000, 2, 3, false};
    const Trial start{burn, {30}, 30, {{0, Apply}}};
    auto once = start;
    once.due.insert({1500, Apply});
    once.due.insert({2000, Tick, 1, 1, 2});
    // 不维护事件表时，用施加时刻分割时间轴，已算出的下一跳随刷新保留。
    const auto before = ticks_before(0, burn.duration_ms, burn.interval_ms, burn.interval_ms, 1500);
    const auto after = ticks_before(0, 1500 + burn.duration_ms, burn.interval_ms, before.next_ms, 5000);
    check(before.valid && before.count == 1 && after.valid && after.first_ms == 2000 &&
          after.count == 3 && after.next_ms == 5000, "刷新前一跳，刷新后三跳");
    auto steps = once;
    once.advance(5000);
    for (int ms = 0; ms < 4500; ms += 100) steps.advance(ms);
    check(steps.stacks == 2 && steps.instance == 1 && steps.end_ms == 4500, "刷新保留实例并延长有效期");
    steps.advance(4500);
    check(!steps.stacks, "到达刷新后的截止时间立即失效");
    steps.advance(5000);
    check(once.changes == Changes{{1000, -3}, {2000, -6}, {3000, -6}, {4000, -6}} &&
          once.target.hp == 9 && !once.stacks, "刷新应保留跳点，重复事件只扣一次");
    check(steps.changes == once.changes && steps.target == once.target && !steps.stacks,
          "大步补算与逐步处理应一致");

    auto expired = start;
    expired.advance(3000);
    check(expired.target.hp == 24 && !expired.stacks, "到期时刻不再扣血");
    auto capped = start;
    capped.due.insert({1000, Apply});
    capped.due.insert({2000, Apply});
    capped.advance(2000);
    check(capped.target.hp == 18 && capped.stacks == 2 && capped.end_ms == 5000, "满层仅刷新时长");

    auto cleared = start;
    cleared.due.insert({1000, Dispel, 1, 1});
    auto reapplied = cleared;
    cleared.advance(3000);
    check(cleared.changes.empty() && !cleared.stacks, "驱散应阻止同刻及以后的跳点");
    reapplied.due.insert({1000, Apply});
    reapplied.advance(4000);
    check(reapplied.instance == 2 && reapplied.changes == Changes{{2000, -3}, {3000, -3}},
          "驱散后重施应使用新实例，旧到期通知和跳点失效");

    auto down = start;
    down.target.hp = 2;
    down.advance(3000);
    check(!down.stacks && down.changes == Changes{{1000, -2}}, "倒地后停止周期效果");
    auto respawn = start;
    respawn.advance(500);
    ++respawn.life;
    respawn.instance = respawn.stacks = 0;
    respawn.due.insert({500, Apply, respawn.life});
    respawn.advance(3500);
    check(respawn.changes == Changes{{1500, -3}, {2500, -3}}, "换代后复用实例号也不能接收旧事件");

    Trial regen{{1500, 500, 1, 4, true}, {25}, 30, {{0, Apply}}};
    regen.advance(1500);
    check(regen.changes == Changes{{500, 4}, {1000, 1}} && regen.target.hp == 30, "周期治疗受上限约束");
}

enum class Source { Direct, Periodic, Reflected };
std::int32_t triggered(Source source, const StrikeResult& hit, std::int32_t rate_bp) {
    check(rate_bp >= 0 && rate_bp <= full_bp, "触发比例非法");
    if (source != Source::Direct) return 0;
    return static_cast<std::int32_t>(std::int64_t{hit.applied} * rate_bp / full_bp);
}

void test_triggers() {
    constexpr auto drain_bp = 2000, reflect_bp = 1000;
    const auto hit = damage({50, 10}, 40);
    check(hit.damage == 40 && hit.absorbed == 10 && hit.applied == 30, "直击先消耗护盾");
    const auto drain = triggered(Source::Direct, hit, drain_bp);
    check(resolve_heal(40, 50, drain) == HealResult{HitStatus::Success, 6, 46} &&
          resolve_heal(48, 50, drain) == HealResult{HitStatus::Success, 2, 50}, "吸血只按实际扣血恢复");

    const auto reflected = damage({40}, triggered(Source::Direct, hit, reflect_bp));
    check(reflected.applied == 3 && !triggered(Source::Reflected, reflected, full_bp) &&
          !triggered(Source::Periodic, hit, full_bp), "周期和反伤不能触发派生效果");
    const auto overkill = damage({10, 10}, 40);
    check(triggered(Source::Direct, overkill, drain_bp) == 2 &&
          triggered(Source::Direct, overkill, reflect_bp) == 1, "过量伤害不能放大吸血或反伤");
}
} // namespace

int main() {
    test_periodic();
    test_triggers();
}
