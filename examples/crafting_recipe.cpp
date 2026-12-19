#include <gametools/crafting/recipe.hpp>

int main() {
    using namespace gametools::crafting;
    // 一批消耗两份原料，产出一份成品。生产两批，成品领取前不计入库存。
    const Ingredient inputs[]{{0, 2}};
    const Ingredient outputs[]{{1, 1}};
    const std::int32_t available[]{4, 0};
    RecipeLine lines[2]{};
    const auto result = plan_recipe(inputs, outputs, 2, available, lines);
    if (result.status != RecipeStatus::Success) return 1;
    return lines[0].consume == 4 && lines[1].produce == 2 && available[1] == 0 ? 0 : 2;
}
