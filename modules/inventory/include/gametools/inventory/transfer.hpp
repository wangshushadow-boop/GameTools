#pragma once
#include <cstdint>

namespace gametools::inventory {

enum class TransferPolicy { AllOrNothing, AllowPartial };
enum class TransferStatus { Success, InvalidInput, InsufficientSource, NoCapacity };

struct TransferPlan {
    TransferStatus status;
    std::int32_t quantity;
};

// 仅计算同类物品的转移量。调用方在提交前复核两个槽位的版本。
[[nodiscard]] TransferPlan plan_transfer(
    std::int32_t source, std::int32_t destination, std::int32_t capacity,
    std::int32_t requested, TransferPolicy policy = TransferPolicy::AllOrNothing) noexcept;

} // namespace gametools::inventory
