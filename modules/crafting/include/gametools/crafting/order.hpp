#pragma once
#include <gametools/crafting/recipe.hpp>

namespace gametools::crafting {

enum class OrderStage : std::uint8_t { Idle, Running, Ready, Refund, Collected };
enum class OrderStatus { Success, InvalidInput, InvalidTransition, NoCapacity };

struct OrderPlan {
    OrderStatus status;
    OrderStage next;
};

[[nodiscard]] constexpr bool can_start_order(OrderStage stage) noexcept {
    return stage == OrderStage::Idle || stage == OrderStage::Collected;
}

[[nodiscard]] constexpr bool can_collect_order(OrderStage stage) noexcept {
    return stage == OrderStage::Ready || stage == OrderStage::Refund;
}

// 运行时可能有两种互斥结果。结算后只认已确定的结果，不再受设施状态影响。
struct OrderDelivery { bool output, refund; };

[[nodiscard]] constexpr OrderDelivery order_delivery(OrderStage stage, bool refundable) noexcept {
    return {stage == OrderStage::Ready || stage == OrderStage::Running,
            stage == OrderStage::Refund || (stage == OrderStage::Running && refundable)};
}

// 下调容量时保护所有在途工单的投入和产出，避免新上限破坏已有快照。
[[nodiscard]] constexpr bool fits_order_capacity(OrderStage stage, std::int32_t input,
                                                std::int32_t output, std::int32_t limit) noexcept {
    if (limit < 0) return false;
    const auto [product, refund] = order_delivery(stage, true);
    return (product || refund || can_start_order(stage)) &&
           (!product || (output >= 0 && output <= limit)) && (!refund || (input >= 0 && input <= limit));
}

// 同一工单的成品与退料互斥。查询单项预留时，任一侧缺少该物品按零计。
[[nodiscard]] std::int32_t delivery_bound(std::span<const std::int32_t> output,
                                          std::span<const std::int32_t> refund, std::size_t item) noexcept;

// 多个工单互相独立，按物品累加每单的预留量。
// 每张工单至少有一种结果。输入非空时必须与上限等长且不与其重叠，拒绝时不改上限。
[[nodiscard]] bool reserve_delivery(std::span<std::int32_t> totals,
                                    std::span<const std::int32_t> output,
                                    std::span<const std::int32_t> refund) noexcept;

// 使用已通过 plan_recipe 的明细，按扣料后的余量核对成品容量并封存投入与产出。
// 各数组按同一物品索引等长排列，输出与其他数组不重叠。拒绝时不写输出。
[[nodiscard]] OrderPlan plan_order_start(OrderStage stage, std::span<const RecipeLine> lines,
                                         std::span<const std::int32_t> available,
                                         std::span<const std::int32_t> capacities,
                                         std::span<std::int32_t> inputs,
                                         std::span<std::int32_t> outputs) noexcept;

// 仅加工中的工单响应完工或设施丢失，已确定的领取内容不会被后续事件改写。
[[nodiscard]] OrderStage finish_order(OrderStage stage, bool facility_available) noexcept;

// 按开工快照写入整笔待领数量。调用方入库成功后才提交 next，失败可按原阶段重试。
[[nodiscard]] OrderPlan plan_collection(OrderStage stage, std::span<const std::int32_t> inputs,
                                        std::span<const std::int32_t> outputs,
                                        std::span<std::int32_t> received) noexcept;

} // namespace gametools::crafting
