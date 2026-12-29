#pragma once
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
};

// 生命代次为正，时间和距离平方非负且有限。半径边界始终包含，时间上界由调用方指定。
[[nodiscard]] bool qualifies_for_credit(Contribution input) noexcept;

} // namespace gametools::combat
