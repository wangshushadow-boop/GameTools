#include <gametools/crafting/recipe.hpp>
#include <gametools/equipment/loadout.hpp>
#include <gametools/inventory/batch.hpp>
#include <array>

int main() {
    using namespace gametools;
    using namespace crafting;
    using Counts = std::array<std::int32_t, 4>;
    // 木材、木板、金属、独立背包。上限 0 模拟无处存放木板。
    Counts stock{2, 0, 1, 0}, limits{10, 0, 10, 1};
    RecipeLine plan[4]{};
    const Ingredient wood[]{{0, 2}}, plank[]{{1, 1}};
    if (plan_recipe(wood, plank, 1, stock, plan).status != RecipeStatus::Success) return 1;
    if (inventory::apply_batch(stock, Counts{-plan[0].consume}, limits) != inventory::BatchStatus::Success) return 2;

    int pending = plan[1].produce;
    const auto collect = [&] {
        if (!pending || inventory::apply_batch(stock, Counts{0, pending}, limits)
                            != inventory::BatchStatus::Success) return false;
        pending = 0;
        return true;
    };
    if (collect() || pending != 1 || stock != Counts{0, 0, 1, 0}) return 3;
    limits[1] = 1;
    if (!collect() || collect() || stock[1] != 1) return 4;

    const Ingredient parts[]{{1, 1}, {2, 1}}, pack[]{{3, 1}};
    if (plan_recipe(parts, pack, 1, stock, plan).status != RecipeStatus::Success) return 5;
    auto next = stock;
    if (inventory::apply_batch(next, Counts{0, -plan[1].consume, -plan[2].consume, plan[3].produce},
                               limits) != inventory::BatchStatus::Success) return 6;
    using namespace equipment;
    const Item worn[]{{42, 1}};
    std::uint64_t old[1]{};
    const auto result = plan_change(worn, 1, {Action::Equip, {43, 1}}, old);
    if (result.status != Status::Success || result.count != 1 || old[0] != 42) return 7;
    // 只有确认旧件有位置后才提交制作和换装结果。
    if (stock != Counts{0, 1, 1, 0}) return 8;
    stock = next;
    return stock == Counts{0, 0, 0, 1} ? 0 : 9;
}
