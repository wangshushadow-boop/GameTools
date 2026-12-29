#include <gametools/terrain/soil.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::terrain;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "soil_test.cpp:%d\n", line); ++failures; }
    };
    const SoilLimits limits{.25, 1., .5, 2., -1., 10.};
    // 20 平方米送出约 0.1 米土厚，50 平方米只抬高约 0.04 米。
    SoilCell pair[]{{20, 4, 1, SoilDescent{1, .35}}, {50, 0, 1}};
    const auto result = soil_deltas(pair, limits);
    check(result && std::abs((*result)[0] + .1) < 1e-12 &&
          std::abs((*result)[1] - .04) < 1e-12 && pair[0].soil_m == 1, __LINE__);
    pair[0].downhill->grade = .25;
    const auto stable = soil_deltas(pair, limits);
    check(stable && (*stable)[0] == 0 && (*stable)[1] == 0, __LINE__);

    // 请求分别为 1 和 3 立方米，目标只能再收 2 立方米。两处都只送出一半。
    SoilCell fan[]{{2, 5, 1, SoilDescent{2, 2}}, {12, 4, .25, SoilDescent{2, 1}}, {4, 0, 1.5}};
    const auto limited = soil_deltas(fan, limits);
    check(limited && (*limited)[0] == -.25 && (*limited)[1] == -.125 && (*limited)[2] == .5, __LINE__);
    std::swap(fan[0], fan[1]);
    const auto reversed = soil_deltas(fan, limits);
    check(reversed && (*reversed)[0] == -.125 && (*reversed)[1] == -.25 && (*reversed)[2] == .5, __LINE__);
    fan[0].protected_area = true;
    const auto one = soil_deltas(fan, limits);
    check(one && (*one)[0] == 0 && (*one)[1] == -.5 && (*one)[2] == .25, __LINE__);
    fan[2].protected_area = true;
    check(soil_deltas(fan, limits) == std::vector<double>(3), __LINE__);

    // 中点原本已满，这一轮只送不收。下轮才可使用新腾出的空间。
    const SoilCell chain[]{{1, 1, 1, SoilDescent{1, 1}}, {1, -.75, 2, SoilDescent{2, 1}}, {1, -1, 0}};
    const auto step = soil_deltas(chain, limits);
    check(step && (*step)[0] == 0 && (*step)[1] == -.25 && (*step)[2] == .25, __LINE__);
    const SoilCell high[]{{1, 10, 1, SoilDescent{1, 1}}, {1, 9.875, 0}};
    const auto capped = soil_deltas(high, limits);
    check(capped && (*capped)[0] == -.125 && (*capped)[1] == .125, __LINE__);

    using Limits = std::numeric_limits<double>;
    check(!soil_deltas({}, limits), __LINE__);
    const SoilDescent invalid[]{{0, 1}, {2, 1}, {1, 0}, {1, Limits::quiet_NaN()}};
    for (const auto bad : invalid) {
        pair[0].downhill = bad;
        check(!soil_deltas(pair, limits), __LINE__);
    }
    pair[0].downhill = SoilDescent{1, 1};
    pair[1].height_m = 5;
    check(!soil_deltas(pair, limits) && pair[1].height_m == 5 && pair[0].soil_m == 1, __LINE__);
    pair[1].height_m = 0;
    for (double area : {0., -1., Limits::infinity(), Limits::quiet_NaN()}) {
        pair[1].area_m2 = area;
        check(!soil_deltas(pair, limits), __LINE__);
    }
    pair[1].area_m2 = 1;
    pair[1].soil_m = 3;
    check(!soil_deltas(pair, limits), __LINE__);
    check(!soil_deltas(chain, {.25, -1., .5, 2., -1., 10.}), __LINE__);
    const SoilCell overflow[]{{Limits::max(), 4, 2, SoilDescent{1, 2}}, {1, 0, 0}};
    check(!soil_deltas(overflow, {0., 1., 2., 2., -1., 10.}), __LINE__);
    return failures != 0;
}
