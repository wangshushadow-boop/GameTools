#include <gametools/terrain/field.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::terrain {
namespace {

bool valid_distance(double value) noexcept {
    return value >= 0 && std::isfinite(value);
}

std::optional<double> reach(BrushRange range) noexcept {
    const double limit = range.radius + range.band;
    if (range.radius <= 0 || range.band < 0 || !std::isfinite(limit)) return std::nullopt;
    return limit;
}

} // namespace

std::optional<double> falloff(double distance, double width, double strength) noexcept {
    if (!valid_distance(distance) || !std::isfinite(width) || width <= 0 || !std::isfinite(strength))
        return std::nullopt;
    if (distance >= width) return 0;
    const double t = 1 - distance / width;
    return strength * (t * t * (3 - 2 * t));
}

std::optional<double> shell_density(Point position, double radius, double height) noexcept {
    const double surface = radius + height;
    if (radius <= 0 || surface <= 0 || !std::isfinite(surface)) return std::nullopt;
    for (double x : position) if (!std::isfinite(x)) return std::nullopt;
    const double r = std::hypot(position[0], position[1], position[2]);
    if (!std::isfinite(r)) return std::nullopt;
    return r == 0 ? -radius : r - surface;
}

std::optional<BrushBounds> brush_bounds(std::span<const Point> path, BrushRange range) noexcept {
    const auto limit = reach(range);
    if (!limit || path.empty()) return std::nullopt;
    BrushBounds box{path.front(), path.front()};
    for (Point p : path) {
        for (int k = 0; k < 3; ++k) {
            if (!std::isfinite(p[k])) return std::nullopt;
            box.min[k] = std::min(box.min[k], p[k]);
            box.max[k] = std::max(box.max[k], p[k]);
        }
    }
    // 粗筛向外留出距离计算的舍入余量。是否落在带内由逐点查询决定。
    const double margin = *limit * (1 + 4 * std::numeric_limits<double>::epsilon());
    for (int k = 0; k < 3; ++k) {
        box.min[k] -= margin;
        box.max[k] += margin;
        if (!std::isfinite(box.min[k]) || !std::isfinite(box.max[k])) return std::nullopt;
    }
    return box;
}

std::optional<double> apply_brush(double density, double distance, BrushRange range, Brush brush) noexcept {
    const auto limit = reach(range);
    if (!limit || !std::isfinite(density) || !valid_distance(distance) ||
        (brush != Brush::Dig && brush != Brush::Fill))
        return std::nullopt;
    if (distance > *limit) return density;
    const double field = distance - range.radius;
    return brush == Brush::Dig ? std::max(density, -field) : std::min(density, field);
}

} // namespace gametools::terrain
