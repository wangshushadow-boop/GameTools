#pragma once
#include <gametools/building/placement.hpp>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace gametools::building {

// 按绝对分量选有向主轴，相等时按 X、Y、Z 优先。零向量及非有限输入没有方向。
[[nodiscard]] inline int primary_side(const LocalPoint& normal) noexcept {
    int axis = 0;
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(normal[i])) return 0;
        if (std::abs(normal[i]) > std::abs(normal[axis])) axis = i;
    }
    if (normal[axis] == 0) return 0;
    return normal[axis] > 0 ? axis + 1 : -axis - 1;
}

[[nodiscard]] inline LocalPoint face_normal(int side) noexcept {
    LocalPoint normal{};
    if (side && side >= -3 && side <= 3) normal[std::abs(side) - 1] = side > 0 ? 1. : -1.;
    return normal;
}

// 局部接面上的等距接点。沿 Z 递增，端面只有面心。长度参数使用同一单位。
struct AnchorRow {
    LocalPoint first;
    double pitch;
    std::int32_t count;

    // i 须在 [0, count) 内。最近点在两格正中时选前一格。
    [[nodiscard]] LocalPoint at(std::int32_t i) const noexcept {
        return {first[0], first[1], first[2] + i * pitch};
    }
    [[nodiscard]] std::int32_t nearest_index(double z) const noexcept;
    [[nodiscard]] LocalPoint nearest(double z) const noexcept { return at(nearest_index(z)); }

    // 最近格被破坏或占用时才扫描其余格，等距时仍优先较小下标。
    template<class Accept>
    [[nodiscard]] std::optional<LocalPoint> nearest_if(double z, Accept accept) const {
        if (!std::isfinite(z)) return std::nullopt;
        const auto candidate = nearest(z);
        if (accept(candidate)) return candidate;
        std::optional<LocalPoint> result;
        double best = std::numeric_limits<double>::infinity();
        for (std::int32_t i = 0; i < count; ++i) {
            const auto point = at(i);
            const double distance = std::abs(point[2] - z);
            if (distance >= best || point == candidate || !accept(point)) continue;
            result = point;
            best = distance;
        }
        return result;
    }
};

// half 为成品半尺寸，start 为原料从 -Z 端切去的长度，side 用 ±1、±2、±3 表示有向轴。
// 侧面只保留距两端大于 epsilon 的原料格心。整段未留下格心时取面心。
[[nodiscard]] std::optional<AnchorRow> face_anchors(
    LocalPoint half, double start, int side, double pitch, double epsilon) noexcept;

// 方格面上最近的格心及一圈内的四个最近邻。格差便于手动接管时保持相对位置。
using GridPoint = std::array<double,2>;
struct GridSeats {
    GridPoint center;
    std::array<std::array<std::int8_t,2>,4> neighbors;
};

// 半格时优先较大的格号。邻位以格数为单位，按到 point 的距离从近到远排列。
[[nodiscard]] std::optional<GridSeats> grid_seats(GridPoint point, GridPoint origin, double pitch) noexcept;

} // namespace gametools::building
