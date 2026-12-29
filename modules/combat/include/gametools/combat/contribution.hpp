#pragma once
#include <cmath>
#include <cstdint>

namespace gametools::combat {

enum class Deadline : std::uint8_t { Exclusive, Inclusive };

struct Contribution {
    std::int32_t hit_life;
    std::int32_t current_life;
    double at_seconds;
    double expires_seconds;
    double distance_squared;
    double range_squared;
    Deadline deadline;

    [[nodiscard]] constexpr bool same_life() const noexcept {
        return hit_life > 0 && hit_life == current_life;
    }
};

// 生命代次为正，时间和距离平方非负且有限。半径边界始终包含，时间上界由调用方指定。
[[nodiscard]] inline bool qualifies_for_credit(Contribution input) noexcept {
    if (!input.same_life() ||
        !(input.distance_squared >= 0 && input.distance_squared <= input.range_squared) ||
        !std::isfinite(input.range_squared) ||
        !(input.at_seconds >= 0) ||
        !std::isfinite(input.expires_seconds)) return false;

    return (input.deadline == Deadline::Inclusive && input.at_seconds <= input.expires_seconds) ||
        (input.deadline == Deadline::Exclusive && input.at_seconds < input.expires_seconds);
}

} // namespace gametools::combat
