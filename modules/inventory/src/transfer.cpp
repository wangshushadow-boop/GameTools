#include <gametools/inventory/transfer.hpp>
#include <algorithm>

namespace gametools::inventory {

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
