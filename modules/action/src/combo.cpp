#include <gametools/action/combo.hpp>
#include <algorithm>

namespace gametools::action {
namespace {

std::int64_t after(std::int64_t start, std::int64_t duration) noexcept {
    if (duration <= 0) return start;
    return start > INT64_MAX - duration ? INT64_MAX : start + duration;
}

} // namespace

ChargeStage charge_stage(std::int64_t held_ms, std::int32_t light_ms,
                         std::int32_t heavy_ms, std::int32_t full_ms) noexcept {
    if (held_ms < light_ms || light_ms <= 0 || light_ms >= heavy_ms || heavy_ms >= full_ms) {
        return ChargeStage::Tap;
    }
    if (held_ms < heavy_ms) return ChargeStage::Light;
    return held_ms < full_ms ? ChargeStage::Heavy : ChargeStage::Full;
}

std::int32_t charged_power(std::int64_t held_ms, std::int32_t full_ms,
                           std::int32_t base, std::int32_t step_ms) noexcept {
    if (full_ms <= 0 || base < 0 || step_ms <= 0) return 0;
    const auto steps = std::clamp<std::int64_t>(held_ms, 0, full_ms) / step_ms;
    return static_cast<std::int32_t>(std::min<std::int64_t>(base + steps, INT32_MAX));
}

std::int64_t ComboPlan::expires_at(std::int64_t released_ms, std::int32_t buffer_ms) const noexcept {
    return after(std::max(released_ms, ready_ms), buffer_ms);
}

ComboPlan plan_combo(ComboWindow window, std::int64_t now_ms) noexcept {
    if (!window.step || window.step >= window.steps || window.open_ms < 0 ||
        window.open_ms > window.duration_ms || window.open_ms >= window.close_ms ||
        now_ms >= after(window.started_ms, window.close_ms)) {
        return {after(window.started_ms, window.duration_ms)};
    }
    const auto ready = after(window.started_ms, window.open_ms);
    return {ready, static_cast<std::uint8_t>(now_ms >= ready ? window.step + 1 : 1), true};
}

} // namespace gametools::action
