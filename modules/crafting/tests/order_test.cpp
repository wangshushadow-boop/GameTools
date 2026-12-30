#include <gametools/crafting/order.hpp>
#include <array>

int main() {
    using namespace gametools::crafting;
    using Stage = OrderStage;
    using Status = OrderStatus;
    using Counts = std::array<std::int32_t, 3>;

    static_assert(order_delivery(Stage::Running, false).output && !order_delivery(Stage::Running, false).refund);
    static_assert(order_delivery(Stage::Running, true).refund && order_delivery(Stage::Refund, false).refund);
    static_assert(!fits_order_capacity(Stage::Running, 4, 2, 3) && fits_order_capacity(Stage::Ready, 4, 2, 3));
    static_assert(!fits_order_capacity(Stage(255), 0, 0, 0) && !fits_order_capacity(Stage::Idle, 0, 0, -1));

    // 第一种原料同时也是产物。扣完两份还剩两份，可以再装三份。
    const Ingredient costs[]{{0, 2}, {1, 1}};
    const Ingredient products[]{{0, 3}, {2, 2}};
    const Counts stock{4, 1, 0}, limits{5, 1, 2}, guard{7, 8, 9};
    std::array<RecipeLine, 3> lines{};
    if (plan_recipe(costs, products, 1, stock, lines).status != RecipeStatus::Success) return 1;
    Counts inputs = guard, outputs = guard, received = guard;
    auto start = plan_order_start(Stage::Idle, lines, stock, Counts{5, 1, 1}, inputs, outputs);
    if (start.status != Status::NoCapacity || start.next != Stage::Idle ||
        inputs != guard || outputs != guard) return 2;
    start = plan_order_start(Stage::Idle, lines, stock, limits, inputs, outputs);
    if (start.status != Status::Success || start.next != Stage::Running ||
        inputs != Counts{2, 1, 0} || outputs != Counts{3, 0, 2}) return 3;

    // 开工后重新报价、重复开工和迟到的设施事件都不改变原有领取内容。
    lines[0] = {1, 1, 0};
    for (const auto stage : {Stage::Running, Stage::Ready, Stage::Refund}) {
        const auto busy = plan_order_start(stage, lines, stock, limits, inputs, outputs);
        if (busy.status != Status::InvalidTransition || busy.next != stage ||
            inputs != Counts{2, 1, 0} || outputs != Counts{3, 0, 2}) return 4;
    }
    const auto ready = finish_order(start.next, true);
    const auto refund = finish_order(start.next, false);
    if (ready != Stage::Ready || finish_order(ready, false) != ready ||
        refund != Stage::Refund || finish_order(refund, true) != refund) return 5;

    for (const auto stage : {Stage::Idle, Stage::Running, Stage::Collected}) {
        const auto result = plan_collection(stage, inputs, outputs, received);
        if (result.status != Status::InvalidTransition || result.next != stage || received != guard) return 6;
    }
    if (plan_collection(ready, inputs, Counts{1, 1, -1}, received).status != Status::InvalidInput ||
        plan_collection(refund, {}, outputs, received).status != Status::InvalidInput || received != guard) return 7;

    // 背包拒绝时不提交候选阶段，再次领取应得到相同的完整明细。
    for (const auto stage : {ready, refund}) {
        const auto expected = stage == ready ? outputs : inputs;
        for (int attempt = 0; attempt < 2; ++attempt) {
            received = guard;
            const auto result = plan_collection(stage, inputs, outputs, received);
            if (result.status != Status::Success || result.next != Stage::Collected || received != expected) return 8;
        }
    }

    // 缺料、错长、空配方均不能覆盖旧单。达到整数上限时也按全额扣料后再入库。
    const auto old_inputs = inputs, old_outputs = outputs;
    lines[2].missing = 1;
    if (plan_order_start(Stage::Collected, lines, stock, limits, inputs, outputs).status != Status::InvalidInput ||
        plan_order_start(Stage::Idle, lines, stock, {}, inputs, outputs).status != Status::InvalidInput ||
        plan_order_start(Stage::Idle, {}, {}, {}, {}, {}).status != Status::InvalidInput ||
        inputs != old_inputs || outputs != old_outputs) return 9;
    lines[0] = {INT32_MAX, INT32_MAX, 0};
    lines[2] = {};
    const Counts full{INT32_MAX, 1, 0};
    start = plan_order_start(Stage::Collected, lines, full, full, inputs, outputs);
    if (start.status != Status::Success || start.next != Stage::Running || inputs != full ||
        outputs != Counts{INT32_MAX, 0, 0}) return 10;
    Counts total{};
    const Counts product{2, 0, 1}, returned{1, 4, 0};
    if (!reserve_delivery(total, product, returned) || total != Counts{2, 4, 1}) return 11;
    for (std::size_t i = 0; i < total.size(); ++i)
        if (delivery_bound(product, returned, i) != total[i]) return 14;
    if (delivery_bound({}, returned, 1) != 4 || delivery_bound(product, {}, 2) != 1 ||
        delivery_bound(product, returned, total.size()) != 0) return 15;
    if (!reserve_delivery(total, Counts{0, 1, 2}, {}) || !reserve_delivery(total, {}, Counts{1, 0, 2}) ||
        total != Counts{3, 5, 5}) return 12;
    const auto before = total;
    if (reserve_delivery(total, {}, {}) || reserve_delivery(total, std::span(inputs).first(2), outputs) ||
        reserve_delivery(total, Counts{1, 1, -1}, outputs) || reserve_delivery(total, product, Counts{-1, 0, 0}) ||
        reserve_delivery(total, Counts{1, 1, INT32_MAX}, {}) || total != before) return 13;
    return 0;
}
