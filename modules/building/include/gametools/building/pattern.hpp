#pragma once
#include <array>
#include <cstdint>

namespace gametools::building {

struct PatternLimits {
    std::int32_t max_pieces;
    std::int32_t pieces_per_cell = 1;
    std::int32_t max_side = INT32_MAX; // 只限制平面内的宽和深。
};

struct PatternPlan {
    std::int32_t end_u, end_v; // 锁轴后的末格，超限时仍可用于预览。
    std::int32_t count;        // 含起点的格数。参数非法或超限时为零。

    // 下标须在 [0, count) 内。返回相对起点的格偏移，先走 U，再走 V，最后叠层。
    [[nodiscard]] std::array<std::int32_t, 3> operator[](std::int32_t index) const noexcept;
};

// 末格由调用方投影并取整。线模式保留绝对值较大的分量，相等时保留 U。
[[nodiscard]] PatternPlan plan_pattern(std::int32_t end_u, std::int32_t end_v, std::int32_t layers,
                                       bool line, PatternLimits limits) noexcept;

} // namespace gametools::building
