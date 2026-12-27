#pragma once
#include <cstdint>

namespace gametools::action {

enum class ChargeStage : std::uint8_t { Tap, Light, Heavy, Full };

// 只按实际按住的时长分档。阈值须为严格递增的正数，无效时不授予蓄力。
[[nodiscard]] ChargeStage charge_stage(std::int64_t held_ms, std::int32_t light_ms,
                                       std::int32_t heavy_ms, std::int32_t full_ms) noexcept;

// 每满一步加一点，满蓄后停止增长。参数无效返回 0，溢出时封顶。
[[nodiscard]] std::int32_t charged_power(std::int64_t held_ms, std::int32_t full_ms,
                                         std::int32_t base, std::int32_t step_ms) noexcept;

struct ComboWindow {
    std::int64_t started_ms;
    std::int64_t duration_ms;
    std::int64_t open_ms;
    std::int64_t close_ms;
    std::uint8_t step;  // 从 1 开始。不能接续上一招时传 0，仍需等待收招。
    std::uint8_t steps;
};

struct ComboPlan {
    std::int64_t ready_ms = 0;
    std::uint8_t next_step = 1;
    bool has_window = false; // 本段还有接招窗口，包含等待窗口开放的时间。

    // 提早松手时，从最早可出招时刻开始计算缓存时限。
    [[nodiscard]] std::int64_t expires_at(std::int64_t released_ms, std::int32_t buffer_ms) const noexcept;
};

// 开闭时刻相对起招时间。段数只在实际出手落入 [open_ms, close_ms) 时递增，缓存执行时需重算。
[[nodiscard]] ComboPlan plan_combo(ComboWindow window, std::int64_t now_ms) noexcept;

} // namespace gametools::action
