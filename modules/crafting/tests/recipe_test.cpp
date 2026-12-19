#include <gametools/crafting/recipe.hpp>
#include <array>

int main() {
    using namespace gametools::crafting;
    const Ingredient inputs[]{{0, 1}, {0, 2}, {1, 2}};
    const Ingredient outputs[]{{2, 2}, {2, 1}};
    using Counts = std::array<std::int32_t, 3>;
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
    if (plan_recipe(need, split, 2, available, lines).status != RecipeStatus::Overflow) return 9;
    return 0;
}
