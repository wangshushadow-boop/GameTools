#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

namespace gametools::combat {

// 调用方先判定敌我与可见性。按优先级、距离平方和稳定编号从小到大择优。
struct TargetRank {
    std::int32_t priority;
    double distance_squared;
    std::uint32_t id;

    [[nodiscard]] bool valid() const noexcept {
        return distance_squared >= 0. && std::isfinite(distance_squared);
    }
};

[[nodiscard]] inline bool prefer_target(TargetRank next, std::optional<TargetRank> best) noexcept {
    if (!next.valid()) return false;
    if (!best || !best->valid()) return true;
    if (next.priority != best->priority) return next.priority < best->priority;
    if (next.distance_squared != best->distance_squared) return next.distance_squared < best->distance_squared;
    return next.id < best->id;
}

} // namespace gametools::combat
