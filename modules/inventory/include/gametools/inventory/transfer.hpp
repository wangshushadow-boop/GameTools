#pragma once
#include <cstdint>

namespace gametools::inventory {

enum class TransferPolicy { AllOrNothing, AllowPartial };
enum class TransferStatus { Success, InvalidInput, InsufficientSource, NoCapacity };

struct TransferPlan {
    TransferStatus status;
    std::int32_t quantity;
};

// 从一堆中选择数量，拆分时至少保留一件。无可选数量或保留量无效时返回零。
// requested 可直接传入按 64 位计算的意向量。选量不替代实际转移校验。
[[nodiscard]] std::int32_t select_quantity(std::int32_t total, std::int64_t requested,
                                           std::int32_t reserve = 0) noexcept;

// 仅计算同类物品的转移量。调用方在提交前复核两个槽位的版本。
[[nodiscard]] TransferPlan plan_transfer(
    std::int32_t source, std::int32_t destination, std::int32_t capacity,
    std::int32_t requested, TransferPolicy policy = TransferPolicy::AllOrNothing) noexcept;

} // namespace gametools::inventory
