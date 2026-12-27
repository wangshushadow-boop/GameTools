#include <gametools/planet/path.hpp>
#include <cmath>
#include <limits>
#include <numbers>

using namespace gametools::planet;

// 赤道短弧的最近点与查询方向同经度，距离等于纬度绝对值乘半径。
// 验证内外采样层的整条带，包括跨越 ±π 的路径。
static bool check_equator(double radius) {
    constexpr double width = 6;
    const RadialRange layers{radius - 16, radius + 16};
    const auto at = [](double lon, double lat) -> Point {
        return {std::cos(lon) * std::cos(lat), std::sin(lon) * std::cos(lat), std::sin(lat)};
    };
    for (double start : {-1., .4, 2.5, 4.}) {
        const Point line[] = {at(start, 0), at(start + 1, 0)};
        const auto box = path_bounds(line, radius, width, layers);
        if (!box) return false;
        for (int i = 0; i <= 64; ++i) {
            const double t = i / 64.;
            for (double d : {-width, -1., 0., 1., width}) {
                const auto p = at(start + t, d / radius);
                const auto hit = closest_on_path(p, line, radius);
                if (!hit || std::abs(hit->distance - std::abs(d)) > 1e-12 ||
                    std::abs(hit->t - t) > 1e-12) return false;
                for (double r : {layers.inner, layers.outer})
                    for (int k = 0; k < 3; ++k)
                        if (r * p[k] < box->min[k] || r * p[k] > box->max[k]) return false;
            }
        }
    }
    return true;
}

int main() {
    for (double radius : {100., 200., 250., 300.})
        if (!check_equator(radius)) return 1;
    const auto near = [](double a, double b) { return std::abs(a - b) < 1e-12; };
    const Point x{1, 0, 0}, y{0, 1, 0}, west{-1, 0, 0};
    const Point ridge[] = {x, x, y};
    const auto middle = closest_on_path({1, 1, 1}, ridge, 2);
    if (!middle || middle->segment != 1 || !near(middle->t, .5) ||
        !near(middle->distance, 2 * std::atan(1 / std::sqrt(2.))) ||
        !near(middle->closest[0], std::sqrt(.5)) || !near(middle->closest[1], std::sqrt(.5)) ||
        !near(middle->closest[2], 0)) return 1;
    const auto end = closest_on_path(west, ridge, 2);
    if (!end || !near(end->distance, std::numbers::pi) || end->t != 1 || end->closest != y) return 1;
    const Point detour[] = {x, y, west};
    const auto bend = closest_on_path(y, detour, 2);
    if (!bend || bend->segment != 0 || bend->t != 1 || bend->distance != 0) return 1;
    const auto third = closest_on_path({-1, std::sqrt(3.), 0}, detour, 2);
    if (!third || third->segment != 1 || !near(third->t, 1. / 3.) || !near(third->distance, 0)) return 1;

    // 单点、负半轴、径向区间，以及端点盒会漏掉的短弧中点。
    const Point spot[] = {west};
    const auto single = closest_on_path(x, spot, 2);
    if (!single || single->segment != 0 || single->t != 0 || single->closest != west) return 1;
    const auto band = path_bounds(spot, 100, 5, {90, 110});
    if (!band || band->min[0] > -110 || band->max[0] < -90 || band->max[0] >= 0 ||
        band->max[1] < 110 * std::sin(.05)) return 1;
    const Point arch[] = {{-60, 80, 0}, {60, 80, 0}};
    const auto box = path_bounds(arch, 100, 0, {100, 100});
    if (!box || box->max[1] < 100 || box->min[1] <= 0) return 1;

    const Point ambiguous[] = {x, y, {0, -1, 0}};
    if (closest_on_path(x, ambiguous, 2) || path_bounds(ambiguous, 2, 0, {1, 2}) ||
        closest_on_path(x, {}, 2) || closest_on_path({}, ridge, 2) ||
        path_bounds({}, 100, 0, {90, 110}) || path_bounds(spot, 100, -1, {90, 110}) ||
        path_bounds(spot, 100, 1, {110, 90}) ||
        path_bounds(spot, 100, std::numeric_limits<double>::infinity(), {90, 110})) return 1;
    return 0;
}
