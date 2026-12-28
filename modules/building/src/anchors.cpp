#include <gametools/building/anchors.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::building {

LocalPoint AnchorRow::nearest(double z) const noexcept {
    if (count <= 1 || !(z > first[2])) return first;
    const double step = std::min((z - first[2]) / pitch, double(count - 1));
    // 格距归一化后消除正反坐标变换引入的中点舍入差。
    return at(static_cast<std::int32_t>(std::ceil(step - .5 - 1e-8)));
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

} // namespace gametools::building
