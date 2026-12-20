#include <gametools/math/space.hpp>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <numbers>

int main() {
    using gametools::math::logarithmic_spiral_at_radius;
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "spiral_test.cpp:%d\n", line);
            ++failures;
        }
    };
    constexpr double quarter = std::numbers::pi / 2;
    const auto start = logarithmic_spiral_at_radius(2, 2, 1, quarter);
    check(start && std::abs(start->x) < 1e-12 && start->y == 2, __LINE__);
    for (double sign : {-1.0, 1.0}) {
        const auto p = logarithmic_spiral_at_radius(2, 1, sign * std::log(2.0) / quarter);
        check(p && std::abs(p->x) < 1e-12 && std::abs(p->y - sign * 2) < 1e-12, __LINE__);
    }
    using Limits = std::numeric_limits<double>;
    const auto check_point = [&](double r, double r0, double growth, double angle, int line) {
        const auto p = logarithmic_spiral_at_radius(r, r0, growth);
        check(p && std::abs(p->x / r - std::cos(angle)) < 1e-12 &&
              std::abs(p->y / r - std::sin(angle)) < 1e-12 &&
              std::abs(std::hypot(p->x, p->y) / r - 1) < 1e-12, line);
    };
    // 相邻半径之比恰为 1 + ε，ln(1 + ε) / ε 与 1 相差不足一个 ε。
    const double next = std::nextafter(1024., 2048.);
    for (double sign : {-1.0, 1.0}) {
        const double growth = sign * Limits::epsilon();
        check_point(next, 1024., growth, sign, __LINE__);
        check_point(1024., next, growth, -sign, __LINE__);
        check_point(next, next, growth, 0, __LINE__);
        check_point(std::nextafter(0x1p-1000, 1.), 0x1p-1000, growth, sign, __LINE__);
        check_point(1e200, 1e-200, sign, sign * 400 * std::log(10.), __LINE__);
        check_point(1e-200, 1e200, sign, -sign * 400 * std::log(10.), __LINE__);
    }
    check(!logarithmic_spiral_at_radius(100, 1, Limits::min()), __LINE__);
    for (double bad : {0.0, -1.0, Limits::infinity(), Limits::quiet_NaN()}) {
        check(!logarithmic_spiral_at_radius(bad, 1, 1), __LINE__);
        check(!logarithmic_spiral_at_radius(1, bad, 1), __LINE__);
        if (bad != -1) {
            check(!logarithmic_spiral_at_radius(1, 1, bad), __LINE__);
        }
        if (!std::isfinite(bad)) {
            check(!logarithmic_spiral_at_radius(1, 1, 1, bad), __LINE__);
        }
    }
    return failures != 0;
}
