#include <gametools/terrain/hydrology.hpp>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace gametools::terrain;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "hydrology_test.cpp:%d\n", line); ++failures; }
    };
    const RiverChannel channel{.5, 3., 2., .5, 1.};
    check(river_incision(0, 1, channel) == 0 && river_incision(.99, 1, channel) == 0, __LINE__);
    check(river_incision(1, 0, channel) == .5 && river_incision(1, -.25, channel) == .5, __LINE__);
    check(river_incision(4, .25, channel) == 1.5 && river_incision(100, 1, channel) == 3, __LINE__);
    check(!river_incision(-1, 1, channel) && !river_incision(0, 0, {2, 1, 1, 1, 1}) &&
          !river_incision(1, 1, {0, 1, 1, 1, 0}), __LINE__);

    // 比汇水面积为 10 米，坡度 0.1，TWI 为 ln(100)，落在两个阈值正中。
    const WetnessRange range{.01, 0., std::log(10000.)};
    const auto middle = topographic_wetness(25, 50, .1, range);
    check(middle && std::abs(middle->index - std::log(100.)) < 1e-12 &&
          std::abs(middle->weight - .5) < 1e-12, __LINE__);
    const auto flat = topographic_wetness(25, 50, 0, range);
    const auto valley = topographic_wetness(25, 5000, .01, range);
    const auto ridge = topographic_wetness(25, 25, 10, range);
    check(flat && middle && flat->weight > middle->weight && std::isfinite(flat->index), __LINE__);
    check(valley && ridge && valley->weight == 1 && ridge->weight == 0, __LINE__);
    check(!topographic_wetness(0, 1, 0, range) && !topographic_wetness(2, 1, 0, range) &&
          !topographic_wetness(1, 1, -1, range) && !topographic_wetness(1, 1, 0, {0, 1, 2}) &&
          !topographic_wetness(1, 1, 0, {.1, 2, 2}), __LINE__);
    using Limits = std::numeric_limits<double>;
    for (double bad : {Limits::infinity(), Limits::quiet_NaN()}) {
        check(!river_incision(bad, 0, channel) && !river_incision(0, bad, channel), __LINE__);
        check(!topographic_wetness(1, bad, 0, range) && !topographic_wetness(1, 1, bad, range), __LINE__);
    }
    return failures != 0;
}
