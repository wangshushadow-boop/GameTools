#include <gametools/crafting/recipe.hpp>
#include <array>

namespace {
using namespace gametools::crafting;
using Counts = std::array<std::int32_t, 3>;

bool check_batches() {
    constexpr Counts cost{2, 0, 3};
    std::array<std::int32_t, 4> amounts{0, 0, 0, -1};
    // 用逐批试做对照上限和拒绝顺序。仓满且缺料时先报仓满。
    for (int a = 0; a <= 10; ++a) for (int b = 0; b <= 15; ++b)
        for (int yield = 1; yield <= 3; ++yield) for (int room = 0; room <= 15; ++room) {
            const Counts stock{a, 0, b};
            int maximum = 0;
            for (int i = 1; i * yield <= room && i * 2 <= a && i * 3 <= b; ++i) maximum = i;
            for (int n = 1; n <= 6; ++n) {
                const auto quote = quote_batches(cost, stock, n, yield, room, amounts);
                const auto expected = n * yield > room ? RecipeStatus::NoCapacity :
                    n > maximum ? RecipeStatus::InsufficientMaterials : RecipeStatus::Success;
                if (quote.status != expected || quote.maximum != maximum ||
                    amounts != decltype(amounts){2 * n, 0, 3 * n, -1} || stock != Counts{a, 0, b}) return false;
            }
        }

    const Counts one{1, 0, 0}, stock{INT32_MAX, 0, 0};
    const auto full = quote_batches(one, stock, INT32_MAX, 1, INT32_MAX, amounts);
    if (full.maximum != INT32_MAX || full.status != RecipeStatus::Success ||
        amounts != decltype(amounts){INT32_MAX, 0, 0, -1}) return false;
    const auto before = amounts;
    const auto invalid = [&](Counts units, Counts held, int n, int yield, int room) {
        const auto result = quote_batches(units, held, n, yield, room, amounts);
        return result.status == RecipeStatus::InvalidInput && !result.maximum;
    };
    if (!invalid({}, stock, 1, 1, 1) || !invalid({1, 0, -1}, stock, 1, 1, 1) ||
        !invalid(cost, {4, -1, 4}, 1, 1, 1) || !invalid(cost, stock, 0, 1, 1) ||
        !invalid(cost, stock, 1, 0, 1) || !invalid(cost, stock, 1, 1, -1)) return false;
    return quote_batches(cost, {}, 1, 1, 1, amounts).status == RecipeStatus::InvalidInput &&
        quote_batches(cost, stock, 1, 1, 1, std::span{amounts}.first(2)).status == RecipeStatus::BufferTooSmall &&
        quote_batches(cost, std::span{amounts}.first(3), 1, 1, 1, std::span{amounts}.subspan(1)).status == RecipeStatus::InvalidInput &&
        quote_batches(Counts{1, 0, INT32_MAX}, stock, 2, 1, 2, amounts).status == RecipeStatus::Overflow &&
        quote_batches(one, stock, 2, INT32_MAX, 2, amounts).status == RecipeStatus::Overflow && amounts == before;
}
} // namespace

int main() {
    using namespace gametools::crafting;
    if (!check_batches()) return 50;
    const Ingredient inputs[]{{0, 1}, {0, 2}, {1, 2}};
    const Ingredient outputs[]{{2, 2}, {2, 1}};
    using Lines = std::array<RecipeLine, 4>;
    const RecipeLine guard{7, 8, 9};
    Lines lines{guard, guard, guard, guard};
    Counts available{5, 1, 0};
    const auto before = available;
    auto result = plan_recipe(inputs, outputs, 2, available, lines);
    if (result.status != RecipeStatus::InsufficientMaterials || result.required_size != 3 ||
        available != before || lines != Lines{{{6, 0, 1}, {4, 0, 3}, {0, 6, 0}, guard}}) return 1;
    available = {6, 4, 0};
    result = plan_recipe(inputs, outputs, 2, available, lines);
    if (result.status != RecipeStatus::Success ||
        lines != Lines{{{6, 0, 0}, {4, 0, 0}, {0, 6, 0}, guard}}) return 2;

    const Ingredient need[]{{1, 2}};
    const Ingredient gain[]{{1, 3}};
    result = plan_recipe(need, gain, 1, before, lines);
    if (result.status != RecipeStatus::InsufficientMaterials ||
        lines != Lines{{{}, {2, 3, 1}, {}, guard}}) return 3;
    const auto sentinel = lines;
    result = plan_recipe(inputs, outputs, 1, available, std::span{lines}.first(2));
    if (result.status != RecipeStatus::BufferTooSmall || result.required_size != 3 || lines != sentinel) return 4;
    const Ingredient badIndex[]{{0, 1}, {3, 1}};
    const Ingredient badUnits[]{{0, 0}};
    const auto invalid = [&](std::span<const Ingredient> in, std::span<const Ingredient> out,
                             std::int32_t batches, Counts counts) {
        return plan_recipe(in, out, batches, counts, lines).status == RecipeStatus::InvalidInput && lines == sentinel;
    };
    if (!invalid({}, outputs, 1, available) || !invalid(inputs, {}, 1, available) ||
        !invalid(inputs, badIndex, 1, available) || !invalid(badUnits, outputs, 1, available) ||
        !invalid(inputs, outputs, 0, available) || !invalid(inputs, outputs, 1, {5, 1, -1})) return 5;
    const Ingredient huge[]{{0, INT32_MAX}};
    const Ingredient merge[]{{2, INT32_MAX}, {2, 1}};
    if (plan_recipe(huge, outputs, 2, available, lines).status != RecipeStatus::Overflow || lines != sentinel) return 6;
    if (plan_recipe(inputs, merge, 1, before, lines).status != RecipeStatus::Overflow || lines != sentinel) return 7;
    const Ingredient multiple[]{{0, INT32_MAX}, {1, INT32_MAX}};
    result = plan_recipe(multiple, multiple, 1, Counts{INT32_MAX, INT32_MAX, 0}, lines);
    if (result.status != RecipeStatus::Success || lines[0] != RecipeLine{INT32_MAX, INT32_MAX, 0} ||
        lines[1] != lines[0] || lines[2] != RecipeLine{} || lines[3] != guard) return 8;
    const Ingredient split[]{{0, INT32_MAX / 2}, {0, 1}};
    const auto previous = lines;
    if (plan_recipe(need, split, 2, available, lines).status != RecipeStatus::Overflow || lines != previous) return 9;

    // 两批合计超限，分开统计后索引 2 恰好达到每批上限。产出不能抵扣缺料。
    constexpr auto limit = INT32_MAX / 2;
    const Ingredient large[]{{2, limit - 1}, {0, 2}, {2, 1}};
    const Counts stock{3, 0, 2 * limit - 2};
    result = plan_recipe(large, large, 2, stock, lines);
    if (result.status != RecipeStatus::InsufficientMaterials || result.required_size != stock.size() ||
        lines != Lines{{{4, 4, 1}, {}, {2 * limit, 2 * limit, 2}, guard}}) return 10;
    result = plan_recipe(large, large, 2, Counts{4, 0, 2 * limit}, lines);
    if (result.status != RecipeStatus::Success ||
        lines != Lines{{{4, 4, 0}, {}, {2 * limit, 2 * limit, 0}, guard}}) return 11;

    // 总量超限触发复核后，最后一行才让单个索引超限。两侧失败都保留全部输出。
    const Ingredient over[]{{2, limit - 1}, {0, 2}, {2, 2}};
    const auto prior = lines;
    result = plan_recipe(over, outputs, 2, stock, lines);
    if (result.status != RecipeStatus::Overflow || result.required_size != stock.size() || lines != prior) return 12;
    result = plan_recipe(inputs, over, 2, stock, lines);
    if (result.status != RecipeStatus::Overflow || result.required_size != stock.size() || lines != prior) return 13;
    return 0;
}
