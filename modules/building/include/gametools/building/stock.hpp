#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace gametools::building {

// 长度按统一的整数格计。规格严格递增，后一档是前一档的整倍数。库存按材质分行、规格分列。
struct StockView {
    std::span<const std::int32_t> lengths;
    std::span<const std::int32_t> counts;
};

struct StockNeed {
    std::int32_t material; // 材质和规格均从 0 编号。
    std::int32_t length;
    std::int32_t lock = -1; // -1 允许自动选档。
};

// 返回能容纳需求的最短整根的规格下标。
[[nodiscard]] std::optional<std::int32_t> choose_stock(StockView stock, StockNeed need) noexcept;

// 优先整根。必须拼接时先少余料，再少接缝。成功写入每档用量，失败不改 used。
[[nodiscard]] bool plan_stock_span(StockView stock, StockNeed need, std::int32_t max_pieces,
                                   std::span<std::int32_t> used) noexcept;

// 连续跨距使用调用方统一的长度单位，不按库存格数取整。
struct SpanInterval {
    double start, end;

    // 距最近格线不超过容差时吸附，再约束到区间内。网格以跨距起点为零。
    [[nodiscard]] std::optional<double> snap(double position, double pitch, double tolerance) const noexcept;
};

struct SpanLayout {
    double length;
    std::span<const double> seams; // 内部接缝，不含两端。

    // 仅检查本段边界。复核整条跨距时依次检查全部段。
    [[nodiscard]] std::optional<SpanInterval> segment(std::size_t index) const noexcept;
    // 固定相邻端点。短于下限的余段允许保留但不能再缩短，上限始终有效。无可行位置时返回空值。
    [[nodiscard]] std::optional<SpanInterval> seam_range(std::size_t index, double min_length,
                                                       double max_length) const noexcept;
};

// 按请求顺序逐件选用整根。choices 写入每件的规格下标，remaining 写入剩余库存。
// 两块暂存区分别与需求和库存等长，互不重叠且不与输入重叠。仅成功时可用，输入库存始终不变。
[[nodiscard]] bool plan_stock_group(StockView stock, std::span<const StockNeed> needs,
                                    std::span<std::int32_t> choices, std::span<std::int32_t> remaining) noexcept;

} // namespace gametools::building
