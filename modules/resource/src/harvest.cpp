#include <gametools/resource/harvest.hpp>
#include <algorithm>

namespace gametools::resource {

HarvestResult plan_harvest(std::int32_t remaining, std::int32_t requested,
                           std::int32_t yield_per_unit, std::int32_t free_capacity) noexcept {
    if (remaining < 0 || requested <= 0 || yield_per_unit <= 0 || free_capacity < 0) {
        return {HarvestStatus::InvalidInput, 0, 0, remaining, false};
    }
    if (remaining == 0) return {HarvestStatus::Depleted, 0, 0, 0, false};

    const auto taken = std::min(remaining, requested);
    const auto produced = static_cast<std::int64_t>(taken) * yield_per_unit;
    if (produced > INT32_MAX) return {HarvestStatus::Overflow, 0, 0, remaining, false};
    if (produced > free_capacity) return {HarvestStatus::NoCapacity, 0, 0, remaining, false};
    return {HarvestStatus::Success, taken, static_cast<std::int32_t>(produced),
            remaining - taken, taken == remaining};
}

RespawnResult check_respawn(std::int32_t remaining, std::int32_t maximum,
                            std::int64_t depleted_at_ms, std::int64_t delay_ms,
                            std::int64_t now_ms) noexcept {
    if (maximum <= 0 || remaining < 0 || remaining > maximum ||
        depleted_at_ms < 0 || delay_ms < 0 || now_ms < 0 ||
        (remaining == 0 && depleted_at_ms > now_ms)) {
        return {HarvestStatus::InvalidInput, remaining, false};
    }
    const bool ready = remaining == 0 && now_ms - depleted_at_ms >= delay_ms;
    return {HarvestStatus::Success, ready ? maximum : remaining, ready};
}

} // namespace gametools::resource
