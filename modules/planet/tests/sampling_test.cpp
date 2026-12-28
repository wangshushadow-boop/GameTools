#include <gametools/planet/sampling.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <utility>

using namespace gametools::planet;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "sampling_test.cpp:%d\n", line);
            ++failures;
        }
    };
    using Limits = std::numeric_limits<double>;
    using Ids = std::vector<std::uint32_t>;
    constexpr auto max_ticket = std::numeric_limits<std::uint32_t>::max();
    constexpr double inf = Limits::infinity(), nan = Limits::quiet_NaN();
    const WeightedSite zero[]{{1, 0, 0}, {0, 7, 0}};
    check(weighted_order({}) == Ids{} && weighted_order(zero) == Ids{}, __LINE__);
    const WeightedSite duplicate[]{{1, 2, 1}, {4, 1, 2}, {1, 0, 0}};
    check(!weighted_order(duplicate), __LINE__);
    for (double bad : {-1., inf, nan}) {
        const WeightedSite invalid[]{{1, 2, 3}, {2, 5, bad}};
        check(!weighted_order(invalid) && invalid[0].id == 1 && invalid[1].ticket == 5, __LINE__);
    }
    const WeightedSite extreme[]{{1, 0, Limits::min()}, {2, 1, Limits::min()},
                                 {3, max_ticket - 1, Limits::max()}, {4, max_ticket, Limits::max()}};
    check(weighted_order(extreme) == Ids{4, 3, 2, 1}, __LINE__);

    // 对照直接计算的指数抽样键，覆盖等分、稀疏编号和票号两端。
    WeightedSite sites[]{{9, 1234, 1}, {3, 1234, 1}, {8, 0, 4}, {1, max_ticket, 1}, {7, 59, 0}};
    std::vector<std::pair<double, std::uint32_t>> direct;
    for (const auto& site : sites) {
        if (site.weight == 0) continue;
        const double u = (site.ticket + 0.5) / 4294967296.;
        direct.emplace_back(-std::log(u) / site.weight, site.id);
    }
    std::sort(direct.begin(), direct.end());
    Ids expected;
    for (const auto& item : direct) expected.push_back(item.second);
    check(weighted_order(sites) == expected && sites[0].id == 9 && sites[2].weight == 4, __LINE__);
    std::ranges::reverse(sites);
    check(weighted_order(sites) == expected, __LINE__);

    constexpr double pi = std::numbers::pi;
    constexpr Point x{1, 0, 0}, pole{0, 1, 0}, west{-1, 0, 0};
    const Point occupied[]{{20, 0, 0}};
    check(meets_spacing(x, {}, 2, 2 * pi) == true, __LINE__);
    check(meets_spacing(x, occupied, 2, 0) == true, __LINE__);
    check(meets_spacing(x, occupied, 2, 0.01) == false, __LINE__);
    check(meets_spacing(west, occupied, 2, 2 * pi) == true, __LINE__);
    check(meets_spacing(pole, occupied, 2, pi) == true, __LINE__);
    check(meets_spacing(pole, occupied, 2, std::nextafter(pi, inf)) == false, __LINE__);
    const Point blocked_invalid[]{x, {}};
    check(!meets_spacing(x, blocked_invalid, 2, 1), __LINE__);
    check(!meets_spacing({}, {}, 2, 0) && !meets_spacing({nan, 0, 0}, {}, 2, 0), __LINE__);
    for (double bad : {-1., 0., inf, nan}) check(!meets_spacing(x, {}, bad, 0), __LINE__);
    for (double bad : {-1., std::nextafter(2 * pi, inf), inf, nan})
        check(!meets_spacing(x, {}, 2, bad), __LINE__);

    // 以单位弦长独立检查跨经线的基准球距离。
    const auto equator = [](double angle) -> Point { return {std::cos(angle), 0, std::sin(angle)}; };
    const Point near_west[]{equator(pi - 0.01)};
    for (double angle : {-pi + 0.01, -pi + 0.1, -0.01, 1.5, 2.5}) {
        const auto p = equator(angle);
        const double chord = std::hypot(p[0] - near_west[0][0], p[2] - near_west[0][2]);
        for (double gap : {1., 3., 9., 12., 150., 310.})
            check(meets_spacing(p, near_west, 100, gap) == (chord >= 2 * std::sin(gap / 200)), __LINE__);
    }
    return failures == 0 ? 0 : 1;
}
