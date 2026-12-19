#include <gametools/combat/hit_window.hpp>
#include <algorithm>

namespace gametools::combat {

WindowResult collect_hit_slices(std::span<const HitWindow> windows, std::int64_t duration_ms,
                                std::int64_t from_ms, std::int64_t to_ms, std::span<HitSlice> out) noexcept {
    if (windows.size() > UINT32_MAX || duration_ms <= 0 || from_ms < 0 || from_ms > to_ms || to_ms > duration_ms)
        return {WindowStatus::InvalidInput, 0};

    std::int64_t previous_end = 0;
    std::size_t first = 0, count = 0;
    for (std::size_t i = 0; i < windows.size(); ++i) {
        const auto [begin, end] = windows[i];
        if (begin < previous_end || begin >= end || end > duration_ms)
            return {WindowStatus::InvalidInput, 0};
        previous_end = end;
        if (std::max(begin, from_ms) < std::min(end, to_ms)) {
            if (!count) first = i;
            ++count;
        }
    }
    if (count > out.size()) return {WindowStatus::BufferTooSmall, count};

    // 有序且不重叠，和本步相交的窗口在原表中必定连续。
    for (std::size_t i = 0; i < count; ++i) {
        const auto segment = first + i;
        const auto [begin, end] = windows[segment];
        out[i] = {static_cast<std::uint32_t>(segment), std::max(begin, from_ms), std::min(end, to_ms)};
    }
    return {WindowStatus::Success, count};
}

} // namespace gametools::combat
