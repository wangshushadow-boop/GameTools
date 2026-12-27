#pragma once
#include <cstdint>

namespace gametools::combat {

struct TickBatch {
    bool valid;
    std::int64_t first_ms;
    std::int64_t count;
    std::int64_t next_ms;

    bool operator==(const TickBatch&) const = default;
};

// 从 next_ms 起每隔 interval_ms 一跳，只统计 [start_ms, end_ms) 内严格早于 before_ms 的跳点。
// 时间非负，end_ms 和 next_ms 均须大于 start_ms，间隔为正。返回的下一跳可以达到或越过终点。
// 无到期跳或输入非法、下一跳溢出时，数量为零，首跳和下一跳均保留输入 next_ms。
[[nodiscard]] TickBatch ticks_before(std::int64_t start_ms, std::int64_t end_ms, std::int64_t interval_ms,
                                     std::int64_t next_ms, std::int64_t before_ms) noexcept;

} // namespace gametools::combat
