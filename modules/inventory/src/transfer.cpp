#include <gametools/inventory/transfer.hpp>
#include <algorithm>

namespace gametools::inventory {

std::int32_t select_quantity(std::int32_t total, std::int64_t requested, std::int32_t reserve) noexcept {
    if (reserve < 0 || total <= reserve) return 0;
    return static_cast<std::int32_t>(std::clamp<std::int64_t>(requested, 1, total - reserve));
}

TransferPlan plan_transfer(std::int32_t source, std::int32_t destination,
                           std::int32_t capacity, std::int32_t requested,
                           TransferPolicy policy) noexcept {
    if (source < 0 || destination < 0 || capacity < destination || requested <= 0 ||
        (policy != TransferPolicy::AllOrNothing && policy != TransferPolicy::AllowPartial)) {
        return {TransferStatus::InvalidInput, 0};
    }

    // 先校验再做减法，避免用 destination + requested 判断容量时溢出。
    const auto available = capacity - destination;
    const bool require_all = policy == TransferPolicy::AllOrNothing;
    if (source == 0 || (require_all && requested > source)) {
        return {TransferStatus::InsufficientSource, 0};
    }
    if (available == 0 || (require_all && requested > available)) {
        return {TransferStatus::NoCapacity, 0};
    }
    return {TransferStatus::Success, std::min({source, available, requested})};
}

} // namespace gametools::inventory
