#include <gametools/terrain/path.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

namespace gametools::terrain {
namespace {

double squared_distance(Point a, Point b) noexcept {
    const double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

} // namespace

std::optional<PathHit> closest_on_path(Point position, std::span<const Point> path) noexcept {
    if (path.empty()) return std::nullopt;
    PathHit hit{0, path.front(), 0, 0};
    double nearest = squared_distance(position, hit.closest);
    if (!std::isfinite(nearest)) return std::nullopt;
    for (std::size_t i = 1; i < path.size(); ++i) {
        Point a = path[i - 1], b = path[i];
        if (a == b) continue;
        // 折返重合的线段沿同一方向投影，避免正反插值的舍入差改变归属。
        const bool reversed = b < a;
        if (reversed) std::swap(a, b);
        const double squared = squared_distance(a, b);
        if (!std::isfinite(squared) || squared == 0) return std::nullopt;
        double projection = 0;
        for (int k = 0; k < 3; ++k) projection += (position[k] - a[k]) * (b[k] - a[k]);
        if (!std::isfinite(projection)) return std::nullopt;

        const double t = std::clamp(projection, 0., squared) / squared;
        Point closest{};
        for (int k = 0; k < 3; ++k) closest[k] = std::lerp(a[k], b[k], t);
        const double candidate = squared_distance(position, closest);
        if (!std::isfinite(candidate)) return std::nullopt;
        if (candidate < nearest) {
            nearest = candidate;
            hit = {0, closest, i - 1, reversed ? 1 - t : t};
        }
    }
    if (nearest == 0 && position != hit.closest) return std::nullopt;
    hit.distance = std::sqrt(nearest);
    return hit;
}

} // namespace gametools::terrain
