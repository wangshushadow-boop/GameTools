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
    check(logarithmic_spiral_at_radius(1e200, 1e-200, 1).has_value(), __LINE__);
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
