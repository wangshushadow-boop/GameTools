#include <gametools/building/anchors.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::building {

std::int32_t AnchorRow::nearest_index(double z) const noexcept {
    if (count <= 1 || !(z > first[2])) return 0;
    const double step = std::min((z - first[2]) / pitch, double(count - 1));
    // 格距归一化后消除正反坐标变换引入的中点舍入差。
    return static_cast<std::int32_t>(std::ceil(step - .5 - 1e-8));
}

std::optional<AnchorRow> face_anchors(
    LocalPoint half, double start, int side, double pitch, double epsilon) noexcept {
    if (side == 0 || side < -3 || side > 3 || !std::isfinite(start) || start < 0 ||
        !std::isfinite(pitch) || pitch <= 0 || !std::isfinite(epsilon) || epsilon < 0) return std::nullopt;
    for (const double h : half)
        if (!std::isfinite(h) || h <= 0) return std::nullopt;

    const int axis = std::abs(side) - 1;
    AnchorRow row{face_normal(side), pitch, 1};
    row.first[axis] *= half[axis];
    if (axis == 2) return row;

    const double end = start + 2 * half[2];
    // 格心在 (i + 1/2) * pitch，保证相邻半格仍可分辨后再转换数量。
    if (!(end > start) || !(end / pitch < 0x1p52)) return std::nullopt;
    const double mid = pitch * .5;
    const double first = std::floor((start + epsilon + mid) / pitch);
    const double past = std::ceil((end - epsilon - mid) / pitch);
    if (past <= first) return row;
    if (past - first > std::numeric_limits<std::int32_t>::max()) return std::nullopt;
    row.first[2] = first * pitch + mid - (start + half[2]);
    row.count = static_cast<std::int32_t>(past - first);
    return row;
}

std::optional<GridSeats> grid_seats(GridPoint point, GridPoint origin, double pitch) noexcept {
    if (!std::isfinite(pitch) || pitch <= 0.) return std::nullopt;
    GridSeats seats{};
    GridPoint rest{};
    for (int i = 0; i < 2; ++i) {
        const double u = (point[i]-origin[i])/pitch;
        if (!(std::abs(u) < 0x1p52)) return std::nullopt;
        const double cell = std::floor(u+.5);
        rest[i] = u-cell;
        seats.center[i] = origin[i]+cell*pitch;
        if (!std::isfinite(seats.center[i])) return std::nullopt;
    }
    // 用格距归一化的误差排序，等距时按固定方向取舍。
    constexpr std::array<std::int8_t,2> steps[]{{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    std::array<double,4> scores{};
    scores.fill(std::numeric_limits<double>::infinity());
    for (auto step : steps) {
        const auto x = step[0]-rest[0], y = step[1]-rest[1];
        const double score = x*x+y*y;
        if (score >= scores.back()) continue;
        std::size_t j = scores.size()-1;
        while (j && score < scores[j-1]) {
            scores[j] = scores[j-1];
            seats.neighbors[j] = seats.neighbors[j-1];
            --j;
        }
        scores[j] = score;
        seats.neighbors[j] = step;
    }
    return seats;
}

} // namespace gametools::building
