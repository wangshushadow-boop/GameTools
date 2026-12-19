#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::combat {

struct HitWindow {
    std::int64_t begin_ms;
    std::int64_t end_ms;
};

struct HitSlice {
    std::uint32_t segment; // 原窗口下标，从零开始，同一段跨步保持不变。
    std::int64_t begin_ms;
    std::int64_t end_ms;

    bool operator==(const HitSlice&) const = default;
};

enum class WindowStatus { Success, InvalidInput, BufferTooSmall };

struct WindowResult {
    WindowStatus status;
    std::size_t count; // 成功时为写入数，空间不足时为所需数，非法输入时为零。
};

// 时间为动作内相对毫秒。时长为正，0 <= from_ms <= to_ms <= duration_ms。
// 最多 UINT32_MAX 个非空窗口，均在 [0, duration_ms) 内，按时间排序，可相接、不可重叠。
// 输出各窗口与 [from_ms, to_ms) 的非空交集。输入输出不得重叠，失败不写输出。
[[nodiscard]] WindowResult collect_hit_slices(std::span<const HitWindow> windows, std::int64_t duration_ms,
                                              std::int64_t from_ms, std::int64_t to_ms,
                                              std::span<HitSlice> out) noexcept;

} // namespace gametools::combat
