#pragma once
#include <cstdint>
#include <span>

namespace gametools::inventory {

enum class BatchStatus { Success, InvalidInput, InsufficientSource, NoCapacity };

// 同一索引代表同一种物品。增量为正时入库，为负时扣除。三个视图等长且不重叠。
// 任一项失败时保持全部数量不变。空批次和零增量合法。
[[nodiscard]] BatchStatus apply_batch(std::span<std::int32_t> counts,
                                      std::span<const std::int32_t> deltas,
                                      std::span<const std::int32_t> capacities) noexcept;

} // namespace gametools::inventory
