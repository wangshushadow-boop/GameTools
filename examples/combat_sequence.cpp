#include <gametools/action/action.hpp>
#include <gametools/attributes/value.hpp>
#include <gametools/combat/contact.hpp>
#include <gametools/combat/hit_window.hpp>
#include <gametools/skill/eligibility.hpp>
#include <algorithm>
#include <array>
#include <compare>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace gametools;
using namespace gametools::combat;
using action::Status;
using Time = std::int64_t;
using Slots = std::array<action::Slot, 1>;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

// 本次回放使用同一份招式参数。动作进度与取消窗都按相对毫秒填写。
struct Tuning {
    static constexpr std::size_t segments = 2;
    action::Spec swing{1, 0, 10, 300};
    action::Spec evade{2, 0, 20, 200, 0, 0, 0, 1};
    action::Window cancel[1]{{180, 300, 1}};
    std::array<HitWindow, segments> windows{{{100, 160}, {240, 280}}};
    HitWindow target_evade{100, 130};
    int base = 18, bonus = 2, cost = 25;
    Time cooldown = 2000, buffer = 220;
    Impact impact{false, true, 10, 5000, 6};
};

struct Life {
    unsigned id, generation = 1;
    auto operator<=>(const Life&) const = default;
};

// 模拟服务端检测结果。字段顺序即同一批次的稳定排序顺序。
struct Touch {
    Time at;
    Life source;
    unsigned attack, segment;
    Life target;
    int collider = 0;
    bool hostile = true, visible = true;
    auto operator<=>(const Touch&) const = default;
};
constexpr Life first{0}, second{1}, guard{0}, runner{1};
constexpr Touch samples[]{
    {100, first, 1, 0, guard, 2}, {100, first, 1, 0, runner}, {100, first, 1, 0, guard, 1},
    {150, first, 1, 0, guard}, {150, first, 1, 0, runner}, {160, first, 1, 0, guard},
    {250, first, 1, 1, guard}, {250, first, 1, 1, runner}
};

struct Caster {
    Slots slots{};
    unsigned generation = 1, version = 0, active = 0, issued = 0;
    bool learned = true;
    int stamina = 25, power = 0;
    Time ready_at = 0;
    std::map<unsigned, unsigned> receipts;
    // 本集合只属于该角色当前的攻击实例，无须在每个键里重复存储来源与攻击号。
    std::set<std::pair<unsigned, Life>> contacts;
    bool operator==(const Caster&) const = default;

    unsigned launch(const Tuning& tuning, unsigned request, Time now, unsigned expected_version) {
        if (const auto it = receipts.find(request); it != receipts.end()) return it->second;
        // 空步也会校验整张时段表。无效配置不得消耗资源或留下半个动作。
        if (now < 0 || tuning.cooldown < 0 || tuning.cooldown > INT64_MAX - now ||
            collect_hit_slices(tuning.windows, tuning.swing.duration_ms, 0, 0, {}).status != WindowStatus::Success)
            return 0;
        const auto cast = skill::check_cast(learned, false, stamina, tuning.cost, std::max<Time>(0, ready_at - now));
        if (cast.status != skill::CastStatus::Success || !action::decide(slots, tuning.swing, 0).accepted()) return 0;
        const attributes::Modifier gear[]{{attributes::ModifierKind::Flat, tuning.bonus}};
        const auto attack = attributes::evaluate(tuning.base, gear, 0, INT32_MAX);
        auto staged = slots;
        if (attack.status != attributes::ValueStatus::Success || !action::start(staged, tuning.swing, 0).accepted() ||
            version != expected_version || issued == UINT32_MAX) return 0;
        slots = staged;
        stamina -= cast.spend;
        ready_at = now + tuning.cooldown;
        power = attack.value;
        active = ++issued;
        ++version;
        receipts.emplace(request, active);
        return active;
    }

    void retire() {
        active = 0;
        contacts.clear();
        ++version;
    }
};

struct Target {
    Vitals vitals;
    int stamina, poise;
    bool blocking;
    unsigned generation = 1, version = 0;
    Slots slots{};
    bool operator==(const Target&) const = default;
};

struct Event {
    Touch touch;
    ContactResult result;
    bool operator==(const Event&) const = default;
};

struct Fight {
    // 每次回放复制一份参数，外部调参不改变已启动的攻击。
    const Tuning tuning{};
    Time now = 0;
    std::array<Caster, 2> casters{};
    std::array<Target, 2> targets{Target{{40, 5}, 10, 6, true}, Target{{50, 0}, 0, 0, false}};
    std::vector<Event> log{};
    int defeats = 0;
    auto state() const { return std::tie(now, casters, targets, log, defeats); }
    bool operator==(const Fight& other) const { return state() == other.state(); }

    bool settle(const Touch& t, unsigned source_version, unsigned target_version) {
        auto& a = casters[t.source.id];
        auto& b = targets[t.target.id];
        const auto key = std::pair{t.segment, t.target};
        if (!t.hostile || !t.visible || !a.active || a.active != t.attack || a.generation != t.source.generation ||
            b.generation != t.target.generation || !b.vitals.hp || a.contacts.contains(key)) return false;
        const auto window = tuning.target_evade;
        const bool evading = t.target == runner && window.begin_ms <= t.at && t.at < window.end_ms;
        const Defense defense{evading, true, false, b.blocking, b.stamina, b.poise};
        const DamagePart damage[]{{a.power}};
        const auto result = resolve_contact({damage}, b.vitals, defense, tuning.impact);
        if (result.hit.status != HitStatus::Success || a.version != source_version ||
            b.version != target_version || a.active != t.attack) return false;

        b.vitals = result.hit.after;
        b.stamina = result.stamina_after;
        b.poise = result.poise_after;
        ++b.version;
        a.contacts.insert(key);
        log.push_back({t, result});
        if (result.reaction != Reaction::None) b.blocking = false;
        if (result.reaction == Reaction::Stagger && b.slots[0].active.id)
            check(action::cancel(b.slots, 0) == Status::Success, "失衡时取消动作");
        if (result.reaction == Reaction::Down) {
            check(action::reset(b.slots) == Status::Success, "倒地时清除动作和缓存");
            ++defeats;
        }
        return true;
    }

    // 调用方在打断时刻拆步。所有攻击先裁出本步可检测区间，结算末步后才释放实例。
    void step(Time until, std::span<const Touch> input = samples, bool paused = false) {
        std::vector<Touch> batch;
        for (std::size_t i = 0; i < casters.size(); ++i) {
            auto& a = casters[i];
            if (!a.active) continue;
            const auto& clock = a.slots[0].active;
            const Time from = clock.elapsed_ms;
            const auto status = action::advance(a.slots, 0, until - now, paused);
            check(status == Status::Advanced || status == Status::Completed || status == Status::Success, "推进动作");
            std::array<HitSlice, Tuning::segments> slices{};
            const auto cut = collect_hit_slices(tuning.windows, clock.duration_ms, from, clock.elapsed_ms, slices);
            check(cut.status == WindowStatus::Success, "有效段配置");
            for (const auto& t : input) {
                if (t.source.id != i || t.target.id >= targets.size() || t.at < now || t.at >= until) continue;
                if (t.at - now >= clock.elapsed_ms - from) continue;
                const Time elapsed = from + (t.at - now); // 以本步起点换算，之前的暂停已扣除。
                for (const auto& slice : std::span{slices}.first(cut.count))
                    if (t.segment == slice.segment && slice.begin_ms <= elapsed && elapsed < slice.end_ms)
                        batch.push_back(t);
            }
        }
        std::ranges::sort(batch);
        for (const auto& t : batch)
            settle(t, casters[t.source.id].version, targets[t.target.id].version);
        for (auto& a : casters) {
            if (a.active && a.slots[0].active.complete()) {
                check(action::finish(a.slots, 0) == Status::Success, "末段完成");
                a.retire();
            }
        }
        now = until;
    }
};

void admission() {
    Tuning tuning;
    const auto reject = [&](Caster a, unsigned version = 0) {
        const auto before = a;
        check(!a.launch(tuning, 1, 0, version) && a == before, "拒绝不占动作、不扣费、不记回执");
    };
    Caster a;
    a.learned = false;
    reject(a);
    a.learned = true;
    a.ready_at = 1;
    reject(a);
    a.ready_at = 0;
    a.stamina = 24;
    reject(a);
    a.stamina = 25;
    tuning.base = -1;
    reject(a);
    tuning = {};
    tuning.windows.back().end_ms = tuning.swing.duration_ms + 1;
    reject(a);
    tuning = {};
    reject(a, 1);
    check(action::start(a.slots, tuning.evade, 0).accepted(), "占用动作组");
    reject(a);
}

bool consume_evade(const Tuning& tuning, Slots& slots, Time now, unsigned target_generation) {
    const auto peek = action::peek(slots, 0, now);
    if (peek.status != Status::Success || peek.input.id != tuning.evade.id ||
        peek.input.payload != target_generation ||
        skill::check_cast(true, false, 0, 0, 0).status != skill::CastStatus::Success) return false;
    auto staged = slots;
    if (!action::start(staged, tuning.evade, 0, tuning.cancel).accepted() ||
        action::take(staged, 0, now).status != Status::Success) return false;
    slots = staged;
    return true;
}

Fight replay(std::span<const Time> ends, std::span<const Touch> input) {
    Fight f;
    const auto& tuning = f.tuning;
    auto& a = f.casters[0];
    auto& b = f.targets[0];
    check(a.launch(tuning, 8, 0, 0) == 1 && a.power == 20 && !a.stamina && a.ready_at == 2000, "启动双段攻击");
    check(action::start(b.slots, tuning.swing, 0).accepted() &&
          action::offer(b.slots, 0, {tuning.evade.id, tuning.evade.priority, 399, first.generation}, 0) ==
              Status::Success, "目标正在行动并有待处理输入");
    for (const auto end : ends) f.step(end, input);
    check(f.log.size() == 4 && !a.active && a.contacts.empty(), "两段共四次提交");
    const auto& block = f.log[0].result;
    check(f.log[0].touch.collider == 1 && block.outcome == DefenseOutcome::Blocked &&
          block.hit.after == Vitals{35, 0} && block.hit.absorbed == 5 && block.hit.applied == 5 &&
          !block.stamina_after && block.poise_after == 6, "甲只格挡一次");
    check(f.log[1].result.outcome == DefenseOutcome::Evaded && f.log[1].result.hit.after.hp == 50,
          "乙闪避后同段免于重复命中");
    const auto& broken = f.log[2].result;
    check(broken.outcome == DefenseOutcome::GuardBroken && broken.reaction == Reaction::Stagger &&
          broken.poise_broken_now && !b.poise && b.vitals.hp == 15 && !b.slots[0].active.id &&
          f.targets[1].vitals.hp == 30 && !f.defeats, "第二段破防并失衡");
    check(consume_evade(tuning, b.slots, f.now, a.generation), "失衡恢复后重查并执行缓存");
    return f;
}

void tune_and_replay() {
    Tuning edit;
    Fight original{edit};
    edit.cost = 15;
    edit.windows[0].begin_ms = 110;
    edit.impact.block_bp = 7500;
    Fight adjusted{edit};
    for (auto* fight : {&original, &adjusted}) {
        check(fight->casters[0].launch(fight->tuning, 1, 0, 0) == 1, "使用各自的参数启动");
        fight->step(160);
    }
    check(original.log.size() == 2 && adjusted.log.size() == 2 &&
          original.log.front().touch.at == 100 && adjusted.log.front().touch.at == 150 &&
          original.targets[0].vitals.hp == 35 && adjusted.targets[0].vitals.hp == 40 &&
          original.targets[1].vitals.hp == 50 && adjusted.targets[1].vitals.hp == 30 &&
          original.casters[0].stamina == 0 && adjusted.casters[0].stamina == 10,
          "推迟生效帧避开闪避窗，调整格挡减免和费用不污染原回放");
}

void interrupt() {
    Fight f;
    const auto& tuning = f.tuning;
    auto& a = f.casters[0];
    check(a.launch(tuning, 1, 0, 0) == 1, "启动");
    f.step(179);
    const auto& evade = tuning.evade;
    const auto buffered = action::decide(a.slots, evade, 0, tuning.cancel, action::BufferMode::OnConflict);
    check(buffered.status == Status::Buffered &&
          action::offer(a.slots, 0, {evade.id, evade.priority, f.now + tuning.buffer, guard.generation}, f.now) ==
              Status::Success, "取消窗之前只缓存");
    f.step(180);
    auto equal = evade;
    equal.priority = tuning.swing.priority;
    const auto before = a.slots;
    check(!consume_evade(tuning, a.slots, 399, guard.generation) &&
          !consume_evade(tuning, a.slots, f.now, guard.generation + 1) &&
          action::start(a.slots, equal, 0, tuning.cancel).status == Status::Occupied && a.slots == before,
          "过期、换代和同优先级都不消耗缓存");
    check(consume_evade(tuning, a.slots, f.now, guard.generation), "取消窗口左端点打断");
    a.retire();
    f.step(300);
    check(f.log.size() == 2 && a.slots[0].active.id == evade.id && !a.slots[0].pending.id &&
          !a.stamina && a.receipts.size() == 1, "打断后旧段失效且不退款");
}

void pause_and_filter() {
    Fight f;
    check(f.casters[0].launch(f.tuning, 1, 0, 0) == 1, "暂停前启动");
    f.step(100);
    f.step(120, samples, true);
    // 暂停 20 ms 后，第一段对应仿真时间 [120,180)，第二段从 260 ms 开始。
    constexpr Touch probes[]{
        {120, {0, 2}, 1, 0, guard}, {120, first, 2, 0, guard},
        {120, first, 1, 0, guard, 0, false}, {120, first, 1, 0, guard, 1, true, false},
        {180, first, 1, 0, guard}, {290, first, 1, 1, guard}
    };
    f.step(181, probes);
    check(f.log.empty() && f.casters[0].contacts.empty(), "暂停、过期、友方、遮挡、右端点均未命中");
    f.step(320, probes);
    check(f.log.size() == 1 && f.log.front().touch.at == 290, "恢复推进后扣除暂停时长");
}

void retry_and_rewind() {
    Fight f;
    auto& a = f.casters[0];
    auto& b = f.targets[0];
    check(a.launch(f.tuning, 1, 0, 0) == 1, "启动");
    Slots prediction = a.slots, saved{};
    check(action::capture(prediction, saved) == Status::Success, "预测存档");
    const unsigned stale = b.version++;
    const auto before = f;
    check(!f.settle(samples[0], a.version, stale) && f == before, "过期版本不占命中键");
    f.step(160);
    check(f.log.size() == 2 && b.vitals.hp == 35, "刷新后各命中一次");
    const auto committed = f;
    check(action::advance(prediction, 0, 160) == Status::Advanced &&
          action::restore(prediction, saved) == Status::Success && prediction == saved &&
          a.launch(f.tuning, 1, f.now, 0) == 1 && !f.settle(samples[0], a.version, b.version) && f == committed,
          "预测回退和重发不重复扣费或伤害");

    Fight duel;
    for (auto& actor : duel.casters) check(actor.launch(duel.tuning, 1, 0, 0) == 1, "两人同时启动");
    duel.targets[0].vitals = {1, 0};
    const Touch simultaneous[]{{100, second, 1, 0, guard}, {100, first, 1, 0, guard}};
    duel.step(101, simultaneous);
    check(duel.defeats == 1 && duel.log.size() == 1 && duel.log.front().touch.source == first &&
          duel.casters[1].contacts.empty(), "同时击败按来源排序且只通知一次");
}

void finish_target(Fight f) {
    auto& a = f.casters[1];
    auto& b = f.targets[0];
    check(a.launch(f.tuning, 9, f.now, 0) == 1 && action::offer(b.slots, 0, {1, 10, 900}, f.now) == Status::Success,
          "独立攻击");
    constexpr Touch last[]{{400, second, 1, 0, guard}, {550, second, 1, 1, guard}};
    f.step(450, last);
    check(f.log.size() == 5 && f.log.back().result.hit.applied == 15 && f.defeats == 1 &&
          !b.slots[0].active.id && !b.slots[0].pending.id, "倒地清动作与缓存");
    const auto down = f;
    check(a.launch(f.tuning, 9, f.now, 0) == 1 && f == down, "重复请求只查回执");
    b = Target{{40, 5}, 10, 6, true, 2};
    const auto respawned = b;
    f.step(600, last);
    check(b == respawned && f.log.size() == 5 && f.defeats == 1, "复生后拒绝旧代次接触");
}
} // namespace

int main() {
    admission();
    constexpr Time one[]{300}, uneven[]{99, 100, 153, 160, 241, 251, 300};
    std::array<Time, 30> tens{};
    for (int i = 0; i < 30; ++i) tens[i] = (i + 1) * 10;
    auto reversed = std::to_array(samples);
    std::ranges::reverse(reversed);
    const auto baseline = replay(one, samples);
    check(replay(tens, samples) == baseline && replay(uneven, reversed) == baseline, "换步长与乱序回放不一致");
    finish_target(baseline);
    tune_and_replay();
    interrupt();
    pause_and_filter();
    retry_and_rewind();
}
