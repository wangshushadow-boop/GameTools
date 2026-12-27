#include <gametools/planet/path.hpp>
#include "vector.hpp"
#include <algorithm>

namespace gametools::planet {
using namespace detail;
namespace {

// 两种查询沿用同一条短弧定义。每个方向只归一化一次，单点视作零长度段。
template<class Visit>
bool visit_arcs(std::span<const Point> path, Visit visit) noexcept {
    if (path.empty()) return false;
    auto a = radial_direction(path.front());
    if (!a) return false;
    if (path.size() == 1) visit(*a, *a, 0);
    for (std::size_t i = 1; i < path.size(); ++i) {
        const auto b = radial_direction(path[i]);
        if (!b) return false;
        const Point sum = add(*a, *b);
        if (dot(sum, sum) <= parallel_limit * parallel_limit) return false;
        visit(*a, *b, i - 1);
        a = b;
    }
    return true;
}

} // namespace

std::optional<PathHit> closest_on_path(Point direction, std::span<const Point> path, double radius) noexcept {
    const auto p = radial_direction(direction);
    if (!p || !std::isfinite(radius) || radius <= 0) return std::nullopt;

    // 先比较圆心角，最后一次性换算为米。只在更近时替换，共用端点归前段。
    PathHit hit{};
    const bool valid = visit_arcs(path, [&](Point a, Point b, std::size_t segment) {
        if (segment == 0) hit = {angle(*p, a), a, 0, 0};
        const double end = angle(*p, b);
        if (end < hit.distance) hit = {end, b, segment, 1};

        // (a-b) × (a+b) = 2(a × b)，减少近对跖时的相消。
        const Point normal = cross(subtract(a, b), add(a, b));
        if (dot(normal, normal) <= 4 * parallel_limit * parallel_limit) return;
        if (dot(cross(a, *p), normal) <= 0 || dot(cross(*p, b), normal) <= 0) return;
        const auto foot = radial_direction(cross(cross(normal, *p), normal));
        if (!foot) return;
        const double distance = angle(*p, *foot);
        if (distance < hit.distance) {
            const double t = std::clamp(angle(a, *foot) / angle(a, b), 0., 1.);
            hit = {distance, *foot, segment, t};
        }
    });
    if (!valid) return std::nullopt;
    hit.distance *= radius;
    if (!std::isfinite(hit.distance)) return std::nullopt;
    return hit;
}

std::optional<PathBounds> path_bounds(
    std::span<const Point> path, double radius, double half_width, RadialRange range) noexcept {
    if (!std::isfinite(radius) || radius <= 0 || !std::isfinite(half_width) || half_width < 0 ||
        !std::isfinite(range.inner) || !std::isfinite(range.outer) ||
        range.inner < 0 || range.outer < range.inner || range.outer <= 0) return std::nullopt;

    // 单位球上弦长不超过弧长。端点盒再扩张弓高，才能包住向外拱起的弧中段。
    const double width = std::min(2., half_width / radius);
    PathBounds box{{1, 1, 1}, {-1, -1, -1}};
    const bool valid = visit_arcs(path, [&](Point a, Point b, std::size_t) {
        const double sagitta = 1 - 0.5 * length(add(a, b));
        const double margin = sagitta + width + parallel_limit;
        for (int k = 0; k < 3; ++k) {
            box.min[k] = std::min(box.min[k], std::min(a[k], b[k]) - margin);
            box.max[k] = std::max(box.max[k], std::max(a[k], b[k]) + margin);
        }
    });
    if (!valid) return std::nullopt;

    // 负轴上的最小值和正轴上的最大值由外径决定。
    for (int k = 0; k < 3; ++k) {
        box.min[k] = std::max(-1., box.min[k]) * (box.min[k] < 0 ? range.outer : range.inner);
        box.max[k] = std::min(1., box.max[k]) * (box.max[k] > 0 ? range.outer : range.inner);
    }
    return box;
}

} // namespace gametools::planet
