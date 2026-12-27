#include <gametools/building/pattern.hpp>
#include <cstdlib>

namespace gametools::building {

PatternPlan plan_pattern(std::int32_t end_u, std::int32_t end_v, std::int32_t layers,
                         bool line, PatternLimits limits) noexcept {
    if (line) {
        if (std::abs(std::int64_t(end_u)) >= std::abs(std::int64_t(end_v))) end_v = 0;
        else end_u = 0;
    }
    PatternPlan plan{end_u, end_v, 0};
    if (layers <= 0 || limits.pieces_per_cell <= 0 || limits.max_pieces <= 0) return plan;

    // 先按每格件数和层数折算单层预算，避免直接连乘溢出。
    const auto width = std::abs(std::int64_t(end_u)) + 1;
    const auto depth = std::abs(std::int64_t(end_v)) + 1;
    if (width > limits.max_side || depth > limits.max_side ||
        width * depth > limits.max_pieces / limits.pieces_per_cell / layers) return plan;
    plan.count = static_cast<std::int32_t>(width * depth * layers);
    return plan;
}

std::array<std::int32_t, 3> PatternPlan::operator[](std::int32_t index) const noexcept {
    const auto width = std::abs(end_u) + 1;
    const auto depth = std::abs(end_v) + 1;
    const auto row = index / width;
    const auto u = index % width;
    const auto v = row % depth;
    return {end_u < 0 ? -u : u, end_v < 0 ? -v : v, row / depth};
}

} // namespace gametools::building
