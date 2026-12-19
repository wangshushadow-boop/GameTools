#include <gametools/destruction/footprint.hpp>
#include <algorithm>
#include <array>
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
    const SupportPoint sloped[]{{0, 0}, {2, 14}};
    check(supports_load(sloped, {1, 7}, 0), __LINE__);
    check(!supports_load(sloped, {1, 7.00001}, 0), __LINE__);
    const SupportPoint adjacent[]{{184, 0}, {0, 184}};
    check(!supports_load(adjacent, {0, 0}, 40), __LINE__);
    check(supports_load(adjacent, {92, 92}, 0), __LINE__);
    std::array<SupportPoint, 3> triangle{{{0, 0}, {4, 0}, {0, 4}}};
    const auto less = [](SupportPoint a, SupportPoint b) { return a.x != b.x ? a.x < b.x : a.y < b.y; };
    std::ranges::sort(triangle, less);
    do {
        const auto before = triangle;
        check(supports_load(triangle, {1, 1}, 0), __LINE__);
        check(!supports_load(triangle, {3, 3}, 1), __LINE__);
        check(supports_load(triangle, {3, 3}, 1.5), __LINE__);
        check(triangle == before, __LINE__);
    } while (std::ranges::next_permutation(triangle, less).found);
    constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
    const SupportPoint invalid[]{{0, 0}, {1, 1}, {nan, 1}};
    check(!supports_load(invalid, {0, 0}, 1), __LINE__);
    check(!supports_load(line, {0, nan}, 1), __LINE__);
    check(!supports_load(line, {0, 0}, -1), __LINE__);
    check(!supports_load(line, {0, 0}, nan), __LINE__);
    check(!supports_load({}, {0, 0}, 1), __LINE__);
    check(!supports_load(std::span(line).last(2), {2, 0}, 1), __LINE__);
    return errors != 0;
}
