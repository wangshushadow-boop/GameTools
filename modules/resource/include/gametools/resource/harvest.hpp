#pragma once
#include <cstdint>

namespace gametools::resource {

enum class HarvestStatus { Success, InvalidInput, Overflow, Depleted, NoCapacity };

struct HarvestResult {
    HarvestStatus status;
    std::int32_t taken;
    std::int32_t produced;
    std::int32_t remaining_after;
    bool depleted_now;
};

struct RespawnResult {
    HarvestStatus status;
    std::int32_t remaining_after;
    bool respawned;
};

// 请求超过余量时采完余量。背包容不下本次全部产物时不消耗资源。
[[nodiscard]] HarvestResult plan_harvest(std::int32_t remaining, std::int32_t requested,
                                         std::int32_t yield_per_unit, std::int32_t free_capacity) noexcept;

// 仅空点在等待期届满时恢复一次。时间均为同一条仿真时间轴上的非负毫秒值。
[[nodiscard]] RespawnResult check_respawn(std::int32_t remaining, std::int32_t maximum,
                                          std::int64_t depleted_at_ms, std::int64_t delay_ms,
                                          std::int64_t now_ms) noexcept;

} // namespace gametools::resource
