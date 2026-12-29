#include <gametools/planet/sphere.hpp>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>

using namespace gametools::planet;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "sphere_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const auto near = [](std::optional<double> value, double expected) {
        return value && std::abs(*value - expected) < 1e-12;
    };
    constexpr Point x{1, 0, 0}, y{0, 1, 0}, west{-1, 0, 0};
    constexpr double inf = std::numeric_limits<double>::infinity();
    check(!radial_direction({}) && !radial_direction({inf, 0, 1}), __LINE__);
    check(radial_direction({0, 1e-250, 0}) == y, __LINE__);
    check(radial_direction({1e250, 0, 0}) == x, __LINE__);
    check(arc_length(x, {2, 0, 0}, 100) == 0, __LINE__);
    check(near(arc_length(x, {1, 1e-200, 0}, 1e200), 1.), __LINE__);
    check(near(arc_length(x, west, 100), 100 * std::numbers::pi), __LINE__);
    check(!arc_length(x, y, 0) && !arc_length(x, y, inf), __LINE__);

    // 区块内外都可能没有地表。跨过星心的盒即使所有角点都在外部，也可能穿过球壳。
    constexpr RadialRange shell{84, 116};
    check(shell.intersects_box({-10, -10, -10}, {10, 10, 10}) == false, __LINE__);
    check(shell.intersects_box({117, -1, -1}, {120, 1, 1}) == false, __LINE__);
    check(shell.intersects_box({-120, -1, -1}, {120, 1, 1}) == true, __LINE__);
    check(shell.intersects_box({-120, -2, -1}, {-116, 2, 1}) == true, __LINE__);
    check(shell.intersects_box({-84, 0, 0}, {}) == true, __LINE__);
    check(RadialRange{5, 5}.intersects_box({3, 4, 0}, {3, 4, 0}) == true, __LINE__);
    check(RadialRange{0, 1}.intersects_box({}, {}) == true, __LINE__);
    check(!shell.intersects_box(x, {}) && !shell.intersects_box({}, {1, inf, 2}), __LINE__);
    check(!RadialRange{3, 2}.intersects_box({}, x) && !RadialRange{0, 0}.intersects_box({}, x), __LINE__);

    const Point center{0, 100, 0}, edge{10, 100, 0};
    const auto frame = local_frame(center);
    check(frame && frame->to_local(edge) == Point{10, 0, 0}, __LINE__);
    check(near(tangent_height(edge, center, 100), std::sqrt(10100.) - 100), __LINE__);
    check(!tangent_height(x, center, 100) && !tangent_height({0, -1, 0}, center, 100), __LINE__);
    check(!local_frame({}) && !local_frame(center, {}), __LINE__);
    for (Point origin : {center, Point{0, -100, 0}, Point{3, -5, 7}}) {
        const auto pole = local_frame(origin, origin);
        if (!pole) return 1;
        const auto local = pole->to_local(edge);
        if (!local) return 1;
        const auto point = pole->to_planet(*local);
        for (int i = 0; i < 3; ++i) check(point && near((*point)[i], edge[i]), __LINE__);
    }
    return failures == 0 ? 0 : 1;
}
