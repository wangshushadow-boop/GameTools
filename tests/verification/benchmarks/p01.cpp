#include "benchmark.hpp"
#include <gametools/attributes/value.hpp>
#include <gametools/combat/strike.hpp>
#include <gametools/crafting/recipe.hpp>
#include <gametools/loot/draw.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

namespace {

// 一次计时包含多次调用，减小读取时钟的开销。每轮单独预热并验证校验和。
constexpr int calls = 128;
constexpr int rounds = 5;

template<class Operation>
bool profile(const char* name, int size, Operation operation, std::int64_t expected) {
    const auto run = [&] {
        std::int64_t sum = 0;
        for (int i = 0; i < calls; ++i) sum += operation(i);
        return sum;
    };
    const auto correct = [expected](auto sum) { return sum == expected; };
    std::array<double, rounds> medians{};
    std::size_t allocations = 0;
    for (auto& median : medians) {
        benchmark::Measurement m{};
        if (benchmark::measure(m, run, correct) != 0) return false;
        median = 1000.0 * m.median_us / calls;
        allocations = std::max(allocations, m.allocations);
    }
    std::sort(medians.begin(), medians.end());
    std::printf("%s size=%d median_ns_per_call=%.2f max_new_per_sample=%zu checksum=%lld\n",
                name, size, medians[rounds / 2], allocations, static_cast<long long>(expected));
    return true;
}

} // namespace

int main() {
    using namespace gametools;
    std::printf("rounds=%d warmup=%d samples=%d calls_per_sample=%d\n",
                rounds, benchmark::warmup, benchmark::samples, calls);

    std::array<attributes::Modifier, 64> modifiers{};
    modifiers.fill({attributes::ModifierKind::Flat, 1});
    for (const int n : {0, 8, 64}) {
        const auto entries = std::span{modifiers}.first(n);
        if (!profile("attributes", n, [&](int i) {
            const auto result = attributes::evaluate(100 + i, entries, 0, 1000);
            return result.status == attributes::ValueStatus::Success ? result.value : -1;
        }, calls * (100 + n) + calls * (calls - 1) / 2)) return 1;
    }

    std::array<crafting::Ingredient, 128> ingredients{};
    std::array<std::int32_t, 128> available{};
    std::array<crafting::RecipeLine, 128> lines{};
    available.fill(2);
    for (std::uint32_t i = 0; i < ingredients.size(); ++i) ingredients[i] = {i, 1};
    for (const int n : {1, 16, 128}) {
        const auto rows = std::span{ingredients}.first(n);
        const auto counts = std::span{available}.first(n);
        const crafting::Ingredient outputs[]{{0, 1}};
        if (!profile("crafting", n, [&](int) {
            const auto result = crafting::plan_recipe(rows, outputs, 2, counts, lines);
            return result.status == crafting::RecipeStatus::Success ? lines[n - 1].consume + lines[0].produce : -1;
        }, calls * 4)) return 2;
    }

    std::array<std::uint32_t, 256> weights{};
    weights.fill(1);
    for (const int n : {1, 16, 256}) {
        const auto table = std::span{weights}.first(n);
        if (!profile("loot", n, [&](int) {
            const auto result = loot::select_entry(table, n - 1);
            return result.status == loot::LootStatus::Success ? static_cast<int>(result.index) : -1;
        }, calls * (n - 1))) return 3;
    }

    // 交替暴击和普通攻击，分别造成 90 和 60 点实际伤害。
    const combat::DamagePart parts[]{{100, 20, 0, 2500}};
    if (!profile("combat", 1, [&](int i) {
        const auto hit = combat::resolve_strike({parts, i % 2 == 0, 15000}, {100});
        return hit.status == combat::HitStatus::Success ? hit.applied : -1;
    }, calls * 75)) return 4;
    return 0;
}
