#pragma once
#include <limits>

namespace gametools::action {

// 使用同一单调时钟。开始后仅新进度或首次完成能续时，完成后保留最后的确认窗口。
struct ProgressDeadline {
    double until = 0;
    unsigned step = 0;
    bool finished = false;

    constexpr bool expired(double now) const noexcept { return !(now < until); }

    constexpr bool advance(double now, double window, unsigned next, bool finish) noexcept {
        if (finished || expired(now) || (!finish && next <= step) || !(window > 0)) return false;
        const double end = now + window;
        if (!(end > now && end <= std::numeric_limits<double>::max())) return false;
        if (end > until) until = end;
        if (next > step) step = next;
        finished = finish;
        return true;
    }
};

} // namespace gametools::action
