#include <gametools/building/projection.hpp>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "projection_test.cpp:%d\n", line); ++failures; }
    };
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr SnapWindow window{10, 15, 200, 4};
    constexpr LocalPoint half{10, 10, 50};

    check(window.radius(100, false) == 10 && window.radius(200, false) == 10 &&
          window.radius(500, false) == 25 && window.radius(5000, true) == 60, __LINE__);
    check(window.radius(0, false) == 0 && window.radius(200, false) == 10 &&
          SnapWindow{15, 10, 200, 4}.radius(200, false) == 0 &&
          SnapWindow{10, 15, 0, 4}.radius(200, false) == 0, __LINE__);
    check(window.at_edge(4, 10, false) && !window.at_edge(6, 10, false) &&
          window.at_edge(6, 10, true) && !window.at_edge(10, 10, true) &&
          !window.at_edge(4, 0, false), __LINE__);

    const auto aim = [&](double x, bool retained = false) {
        return project_end({x, 0, 250}, {0, 0, -1}, half, 1, window, retained);
    };
    const auto center = aim(0), edge = aim(19);
    check(center && center->score == 0 && center->depth == 200 && center->point == LocalPoint{0, 0, 50}, __LINE__);
    check(edge && edge->depth == 200 && edge->point == LocalPoint{10, 0, 50} &&
          std::abs(edge->score - .045) < 1.e-9, __LINE__);
    check(aim(20) && !aim(22) && aim(22, true) && !aim(26, true), __LINE__);
    check(project_end({30, 0, -550}, {0, 0, 1}, half, -1, window, false).has_value(), __LINE__);
    const auto above = project_end({-200, 0, 56}, {1, 0, 0}, half, 1, window, false);
    check(above && above->point == LocalPoint{10, 0, 50}, __LINE__);

    const auto retained = aim(22, true);
    check(retained && retained->score > 0 && retained->point == LocalPoint{10, 0, 50}, __LINE__);

    check(!project_end({0, 0, 250}, {0, 0, 1}, half, 1, window, true) &&
          !project_end({0, 0, 250}, {0, 0, -1}, half, 0, window, false) &&
          !project_end({0, 0, 250}, {0, 0, -1}, half, 1, {15, 10, 200, 4}, false) &&
          !project_end({nan, 0, 250}, {0, 0, -1}, half, 1, window, false) &&
          !project_end({0, 0, 250}, {0, 0, -2}, half, 1, window, false) &&
          !project_end({0, 0, 250}, {0, 0, -1}, {0, 10, 50}, 1, window, false), __LINE__);
    return failures != 0;
}
