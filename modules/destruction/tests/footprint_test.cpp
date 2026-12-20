#include <gametools/destruction/footprint.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::destruction;

int main() {
    int errors = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "footprint_test.cpp:%d\n", line);
            ++errors;
        }
    };
    const SupportPoint line[]{{-2, 0}, {2, 0}, {2, 0}};
    check(supports_load(line, {0, 0}, 0), __LINE__);
    check(supports_load(line, {0, 1}, 1), __LINE__);
    check(!supports_load(line, {0, 1}, .99), __LINE__);
    check(!supports_load(line, {3, 1}, 1), __LINE__);
    check(supports_load(line, {5, 4}, 5), __LINE__);
    const SupportPoint adjacent[]{{184, 0}, {0, 184}};
    check(!supports_load(adjacent, {0, 0}, 40), __LINE__);
    check(supports_load(adjacent, {92, 92}, 0), __LINE__);
    // 最小非零偏差乘以小于 1 的边长仍可能被舍入为 0。
    constexpr double unit = std::numeric_limits<double>::denorm_min();
    const SupportPoint tiny[]{{0, 0}, {unit, 0}};
    check(!supports_load(tiny, {0, unit}, 0), __LINE__);
    check(!supports_load(tiny, {2 * unit, 0}, 0), __LINE__);
    check(supports_load(tiny, {0, unit}, unit), __LINE__);
    const auto less = [](SupportPoint a, SupportPoint b) { return a.x != b.x ? a.x < b.x : a.y < b.y; };
    for (double s : {1., 1e-200, 1e200}) {
        // 等比缩放不应让线段外点变成共线。投影恰在端点与略越过端点也要区分。
        std::array<SupportPoint, 3> segment{{{0, 0}, {s, 0}, {s, 0}}};
        do {
            const auto before = segment;
            check(supports_load(segment, {s / 2, 0}, 0), __LINE__);
            check(!supports_load(segment, {s / 2, s}, 0), __LINE__);
            check(supports_load(segment, {s / 2, s}, s), __LINE__);
            check(!supports_load(segment, {s / 2, s}, std::nextafter(s, 0.)), __LINE__);
            check(supports_load(segment, {s, 0}, 0), __LINE__);
            check(!supports_load(segment, {-s * 0x1p-56, 0}, 0), __LINE__);
            check(segment == before, __LINE__);
        } while (std::ranges::next_permutation(segment, less).found);

        const SupportPoint diagonal[]{{0, 0}, {2 * s, 14 * s}};
        check(supports_load(diagonal, {s, 7 * s}, 0), __LINE__);
        check(!supports_load(diagonal, {s, 7.00001 * s}, 0), __LINE__);
        std::array<SupportPoint, 3> triangle{{{0, 0}, {0, 4 * s}, {4 * s, 0}}};
        do {
            const auto before = triangle;
            check(supports_load(triangle, {s, s}, 0), __LINE__);
            check(supports_load(triangle, {2 * s, 2 * s}, 0), __LINE__);
            check(!supports_load(triangle, {3 * s, 3 * s}, s), __LINE__);
            check(supports_load(triangle, {3 * s, 3 * s}, 1.5 * s), __LINE__);
            check(triangle == before, __LINE__);
        } while (std::ranges::next_permutation(triangle, less).found);
    }
    constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
    const SupportPoint invalid[]{{0, 0}, {1, 1}, {nan, 1}};
    check(!supports_load(invalid, {0, 0}, 1), __LINE__);
    check(!supports_load(line, {0, nan}, 1), __LINE__);
    check(!supports_load(line, {0, 0}, -1), __LINE__);
    check(!supports_load(line, {0, 0}, nan), __LINE__);
    constexpr auto inf = std::numeric_limits<double>::infinity();
    const SupportPoint infinite[]{{0, 0}, {1, 1}, {inf, 0}};
    check(!supports_load(infinite, {0, 0}, 0), __LINE__);
    check(!supports_load(line, {-inf, 0}, 0), __LINE__);
    check(!supports_load(line, {0, 0}, inf), __LINE__);
    check(!supports_load({}, {0, 0}, 1), __LINE__);
    check(!supports_load(std::span(line).last(2), {2, 0}, 1), __LINE__);
    return errors != 0;
}
