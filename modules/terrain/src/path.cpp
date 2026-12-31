#include <gametools/terrain/path.hpp>
#include <algorithm>
#include <gametools/math/vector_ops.hpp>
#include <utility>

namespace gametools::terrain {
using namespace math::vector_ops;

std::optional<PathHit> closest_on_path(Point position, std::span<const Point> path) noexcept {
    if (path.empty()) return std::nullopt;
    PathHit hit{0, path.front(), 0, 0};
    const auto offset = subtract(position, hit.closest);
    double nearest = dot(offset, offset);
    if (!std::isfinite(nearest)) return std::nullopt;
    for (std::size_t i = 1; i < path.size(); ++i) {
        Point a = path[i - 1], b = path[i];
        if (a == b) continue;
        // 折返重合的线段沿同一方向投影，避免正反插值的舍入差改变归属。
        const bool reversed = b < a;
        if (reversed) std::swap(a, b);
        const auto edge = subtract(b, a);
        const double squared = dot(edge, edge);
        if (!std::isfinite(squared) || squared == 0) return std::nullopt;
        const double projection = dot(subtract(position, a), edge);
        if (!std::isfinite(projection)) return std::nullopt;

        const double t = std::clamp(projection, 0., squared) / squared;
        Point closest{};
        for (int k = 0; k < 3; ++k) closest[k] = std::lerp(a[k], b[k], t);
        const auto gap = subtract(position, closest);
        const double candidate = dot(gap, gap);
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
