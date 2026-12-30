#include <gametools/crafting/order.hpp>
#include <algorithm>

namespace gametools::crafting {

std::int32_t delivery_bound(std::span<const std::int32_t> output,
                            std::span<const std::int32_t> refund, std::size_t item) noexcept {
    return std::max(item < output.size() ? output[item] : 0, item < refund.size() ? refund[item] : 0);
}

bool reserve_delivery(std::span<std::int32_t> totals, std::span<const std::int32_t> output,
                      std::span<const std::int32_t> refund) noexcept {
    if ((output.empty() && refund.empty()) || (!output.empty() && output.size() != totals.size()) ||
        (!refund.empty() && refund.size() != totals.size())) return false;
    for (std::size_t i = 0; i < totals.size(); ++i) {
        if (totals[i] < 0 || (!output.empty() && output[i] < 0) || (!refund.empty() && refund[i] < 0) ||
            delivery_bound(output, refund, i) > INT32_MAX - totals[i]) return false;
    }
    for (std::size_t i = 0; i < totals.size(); ++i) totals[i] += delivery_bound(output, refund, i);
    return true;
}

OrderPlan plan_order_start(OrderStage stage, std::span<const RecipeLine> lines,
                           std::span<const std::int32_t> available, std::span<const std::int32_t> capacities,
                           std::span<std::int32_t> inputs, std::span<std::int32_t> outputs) noexcept {
    if (!can_start_order(stage)) return {OrderStatus::InvalidTransition, stage};
    const auto size = lines.size();
    const OrderPlan invalid{OrderStatus::InvalidInput, stage};
    if (!size || available.size() != size || capacities.size() != size ||
        inputs.size() != size || outputs.size() != size) return invalid;

    bool consumes = false, produces = false;
    for (std::size_t i = 0; i < size; ++i) {
        const auto [consume, produce, missing] = lines[i];
        if (missing || consume < 0 || produce < 0 || consume > available[i] || available[i] > capacities[i])
            return invalid;
        // 先付全额投入，再检查同种物品的产出。用剩余容量比较，避免求和溢出。
        if (produce > capacities[i] - (available[i] - consume)) return {OrderStatus::NoCapacity, stage};
        consumes |= consume > 0;
        produces |= produce > 0;
    }
    if (!consumes || !produces) return invalid;
    for (std::size_t i = 0; i < size; ++i) {
        inputs[i] = lines[i].consume;
        outputs[i] = lines[i].produce;
    }
    return {OrderStatus::Success, OrderStage::Running};
}

OrderStage finish_order(OrderStage stage, bool facility_available) noexcept {
    if (stage != OrderStage::Running) return stage;
    return facility_available ? OrderStage::Ready : OrderStage::Refund;
}

OrderPlan plan_collection(OrderStage stage, std::span<const std::int32_t> inputs,
                          std::span<const std::int32_t> outputs, std::span<std::int32_t> received) noexcept {
    if (!can_collect_order(stage)) return {OrderStatus::InvalidTransition, stage};

    const auto amounts = order_delivery(stage, false).output ? outputs : inputs;
    const OrderPlan invalid{OrderStatus::InvalidInput, stage};
    if (inputs.size() != received.size() || outputs.size() != received.size()) return invalid;
    bool any = false;
    for (const auto amount : amounts) {
        if (amount < 0) return invalid;
        any |= amount > 0;
    }
    if (!any) return invalid;
    std::copy(amounts.begin(), amounts.end(), received.begin());
    return {OrderStatus::Success, OrderStage::Collected};
}

} // namespace gametools::crafting
