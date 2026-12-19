#include "benchmark.hpp"
#include <gametools/combat/contact.hpp>
#include <gametools/combat/heal.hpp>
#include <gametools/combat/hit_window.hpp>
#include <array>
#include <cstdio>

namespace {
using namespace gametools::combat;
constexpr int calls = 128;

template<class Operation>
void profile(const char* name, std::size_t size, Operation op, std::int64_t expected) {
    const auto run = [&] {
        std::int64_t sum = 0;
        for (int i = 0; i < calls; ++i) sum += op(i);
        return sum;
    };
    benchmark::Measurement m{};
    if (benchmark::measure(m, run, [=](auto sum) { return sum == expected; }) != 0) {
        std::fprintf(stderr, "combat.%s size=%zu 校验失败\n", name, size);
        std::exit(1);
    }
    std::printf("combat.%s size=%zu median_ns=%.2f p95_ns=%.2f new_calls=%zu checksum=%lld\n",
                name, size, m.median_us * 1000 / calls, m.p95_us * 1000 / calls,
                m.allocations, static_cast<long long>(expected));
    if (m.allocations) std::exit(1);
}
} // namespace

int main() {
    std::printf("warmup=%d samples=%d calls_per_sample=%d\n", benchmark::warmup, benchmark::samples, calls);
    // 与 bench.p01 一样，普通命中 60、暴击 90，交替输入。
    profile("hit", 1, [](int i) {
        const auto hit = resolve_hit(100, 20, i % 2 == 0, 15000, 2500, 100);
        return hit.status == HitStatus::Success ? hit.applied : -1;
    }, calls * 75);

    std::array<DamagePart, 16> parts;
    parts.fill({100, 25, 5, 2500});
    for (const std::size_t n : {1u, 4u, 16u}) {
        const auto view = std::span{parts}.first(n);
        profile("strike", n, [&](int i) {
            const auto hit = resolve_strike({view, i % 2 == 0, 15000}, {2000, 30});
            return hit.status == HitStatus::Success ? hit.applied + hit.absorbed : -1;
        }, calls * 75 * n);
    }
    for (int hp : {100, 70}) {
        profile("heal", hp, [hp](int) {
            const auto heal = resolve_heal(hp, 100, 20);
            return heal.status == HitStatus::Success ? heal.restored : -1;
        }, hp == 100 ? 0 : 20 * calls);
    }

    std::array<HitWindow, 16> windows{};
    std::array<HitSlice, 16> slices{};
    for (int i = 0; i < 16; ++i) windows[i] = {10 * i, 10 * i + 5};
    for (const std::size_t n : {0u, 2u, 16u}) {
        const auto track = std::span{windows}.first(n);
        profile("slices", n, [&](int) -> std::int64_t {
            const auto step = collect_hit_slices(track, 160, 0, 160, slices);
            if (step.status != WindowStatus::Success) return -1;
            return step.count ? slices[step.count - 1].end_ms : 0;
        }, n ? (10 * n - 5) * calls : 0);
    }

    // 消费生命、护盾、体力和韧性的结果，防止优化掉某一条分支。
    const Strike attack{std::span{parts}.first(1), true, 15000};
    const Impact impact{true, true, 10, 5000, 6};
    const auto contact = [&](const char* name, Defense defense, DefenseOutcome expected, int checksum) {
        profile(name, 1, [&](int) {
            const auto r = resolve_contact(attack, {100, 30}, defense, impact);
            if (r.hit.status != HitStatus::Success || r.outcome != expected) return -1;
            return r.hit.applied + r.hit.absorbed + r.stamina_after + r.poise_after;
        }, checksum * calls);
    };
    contact("contact", {false, true, false, false, 10, 6}, DefenseOutcome::Hit, 100);
    contact("parry", {false, true, true, true, 10, 6}, DefenseOutcome::Parried, 16);
    contact("block", {false, true, false, true, 10, 6}, DefenseOutcome::Blocked, 51);
    contact("break", {false, true, false, true, 9, 6}, DefenseOutcome::GuardBroken, 90);
}
