#include <gametools/planet/sphere.hpp>
#include "vector.hpp"
#include <algorithm>
#include <limits>

namespace gametools::planet {
using namespace detail;
namespace {

bool finite(Point p) noexcept {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
}

} // namespace

std::optional<Point> radial_direction(Point position) noexcept {
    if (!finite(position)) return std::nullopt;
    const double largest = std::max({std::abs(position[0]), std::abs(position[1]), std::abs(position[2])});
    if (largest == 0) return std::nullopt;
    for (double& x : position) x /= largest;
    return scale(position, 1 / length(position));
}

std::optional<double> arc_length(Point from, Point to, double radius) noexcept {
    const auto a = radial_direction(from);
    const auto b = radial_direction(to);
    if (!a || !b || !std::isfinite(radius) || radius <= 0) return std::nullopt;
    const double distance = angle(*a, *b) * radius;
    if (!std::isfinite(distance)) return std::nullopt;
    return distance;
}

bool RadialRange::valid() const noexcept {
    return inner >= 0 && inner <= outer && outer > 0 && std::isfinite(outer);
}

std::optional<bool> RadialRange::intersects_box(Point min, Point max) const noexcept {
    if (!valid() || !finite(min) || !finite(max)) return std::nullopt;

    // 各轴独立取离原点最近和最远的坐标。盒内所有半径恰好覆盖两者之间的区间。
    Point closest, farthest;
    for (int k = 0; k < 3; ++k) {
        if (min[k] > max[k]) return std::nullopt;
        closest[k] = std::clamp(0., min[k], max[k]);
        farthest[k] = std::max(std::abs(min[k]), std::abs(max[k]));
    }
    const double low = std::hypot(closest[0], closest[1], closest[2]);
    const double high = std::hypot(farthest[0], farthest[1], farthest[2]);
    // 仅在边界为长度计算留舍入余量，避免粗筛漏掉相切块。
    constexpr double slack = 4 * std::numeric_limits<double>::epsilon();
    return low - outer <= outer * slack && inner - high <= inner * slack;
}

std::optional<LocalFrame> local_frame(Point origin, Point forward) noexcept {
    const auto up = radial_direction(origin);
    const auto hint = radial_direction(forward);
    if (!up || !hint) return std::nullopt;
    Point right = cross(*hint, *up);
    if (length(right) <= parallel_limit) {
        Point axis{};
        int least = 0;
        for (int i = 1; i < 3; ++i)
            if (std::abs((*up)[i]) < std::abs((*up)[least])) least = i;
        axis[least] = 1;
        right = cross(axis, *up);
    }
    // 由径向重新构造右轴，避免近乎平行的输入放大径向误差。
    const auto back = radial_direction(cross(right, *up));
    if (!back) return std::nullopt;
    return LocalFrame{origin, cross(*up, *back), *up, *back};
}

std::optional<Point> LocalFrame::to_local(Point position) const noexcept {
    const Point delta = subtract(position, origin);
    const Point local{dot(delta, right), dot(delta, up), dot(delta, back)};
    if (!finite(local)) return std::nullopt;
    return local;
}

std::optional<Point> LocalFrame::to_planet(Point local) const noexcept {
    const Point offset = add(add(scale(right, local[0]), scale(up, local[1])), scale(back, local[2]));
    const Point position = add(origin, offset);
    if (!finite(position)) return std::nullopt;
    return position;
}

std::optional<double> tangent_height(Point direction, Point center, double radius) noexcept {
    const auto ray = radial_direction(direction);
    const auto normal = radial_direction(center);
    if (!ray || !normal || !std::isfinite(radius) || radius <= 0) return std::nullopt;
    const double cosine = dot(*ray, *normal);
    if (cosine <= parallel_limit) return std::nullopt;
    const double height = std::hypot(center[0], center[1], center[2]) / cosine - radius;
    if (!std::isfinite(height)) return std::nullopt;
    return height;
}

} // namespace gametools::planet
