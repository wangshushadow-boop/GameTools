#include <gametools/crafting/recipe.hpp>
#include <gametools/economy/trade.hpp>
#include <gametools/inventory/batch.hpp>
#include <gametools/loot/draw.hpp>
#include <gametools/quest/progress.hpp>
#include <gametools/resource/harvest.hpp>
#include <gametools/skill/eligibility.hpp>
#include <array>

int main() {
    using namespace gametools;
    using namespace quest;
    using Counts = std::array<std::int32_t, 5>;
    // 木材、金属、砖、木板、背包。每一笔先算后提交。
    Counts bag{}, limits{10, 10, 1, 1, 1};
    std::int64_t balance = 0;
    const auto settle = [&](Counts delta, std::int64_t change) {
        const auto wallet = economy::plan_balance(balance, change);
        if (wallet.status != economy::TradeStatus::Success ||
            inventory::apply_batch(bag, delta, limits) != inventory::BatchStatus::Success) return false;
        balance = wallet.balance_after;
        return true;
    };
    auto task = advance(1, {}, {EventKind::Accept});
    auto wood = resource::plan_harvest(8, 8, 1, 10);
    auto metal = resource::plan_harvest(3, 3, 1, 10);
    if (wood.remaining_after || metal.remaining_after || !settle({wood.produced, metal.produced}, 0)) return 1;
    // 同场击败。个人战利品另存待领，不影响交易账目。
    const std::uint32_t weights[]{2, 1};
    const auto reward = loot::select_entry(weights, 2);
    if (reward.status != loot::LootStatus::Success || reward.index != 1) return 2;
    task = advance(1, task.next, {EventKind::Progress, 1});
    if (!task.became_ready) return 3;
    const auto claim = [&] {
        auto result = advance(1, task.next, {EventKind::Claim});
        if (!result.claim_requested || !settle({}, 100)) return false;
        task = result;
        return true;
    };
    if (!claim() || claim() || balance != 100) return 4;

    const auto sale = economy::quote(10, 2, 0);
    const auto buy = economy::quote(10, 1, 0);
    if (sale.status != economy::TradeStatus::Success || buy.status != economy::TradeStatus::Success ||
        !settle({0, -2}, sale.seller_gets) || balance != 120) return 5;
    if (!settle({0, 0, 1}, -buy.buyer_pays) || settle({0, 0, 1}, -buy.buyer_pays) || balance != 110) return 6;
    constexpr std::int64_t price = 10;
    if (skill::check_learn(false, true, price) != skill::LearnStatus::Success ||
        !settle({}, -price) || balance != 100 ||
        skill::check_learn(true, true, price) != skill::LearnStatus::AlreadyKnown) return 7;
    if (!settle({}, -100) || settle({}, -100) || balance != 0) return 8;
    if (!settle({-2, 0, -1}, 0) || !settle({-4}, 0) || bag != Counts{2, 1}) return 9;
    using namespace crafting;
    RecipeLine lines[5]{};
    const Ingredient input[]{{0, 2}}, output[]{{3, 1}};
    if (plan_recipe(input, output, 1, bag, lines).status != RecipeStatus::Success ||
        !settle({-lines[0].consume}, 0) || !settle({0, 0, 0, lines[3].produce}, 0)) return 10;
    if (!settle({0, -1, 0, -1, 1}, 0) || bag != Counts{0, 0, 0, 0, 1}) return 11;
    return 0;
}
