#include <gametools/building/pattern.hpp>
#include <cstdio>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "pattern_test.cpp:%d\n", line); ++failures; }
    };
    using Cell = std::array<std::int32_t, 3>;
    const auto line = plan_pattern(-2, 2, 1, true, {3});
    check(line.count == 3 && line.end_v == 0 && line[2] == Cell{-2, 0, 0}, __LINE__);
    const auto vertical = plan_pattern(1, -2, 1, true, {3});
    check(vertical.count == 3 && vertical.end_u == 0 && vertical[2] == Cell{0, -2, 0}, __LINE__);

    // 每格复制整组，预算恰好够两层。少一件时不返回部分阵列。
    const auto grid = plan_pattern(-2, 1, 2, false, {36, 3});
    check(grid.count == 12 && grid[0] == Cell{} && grid[1] == Cell{-1, 0, 0} &&
          grid[3] == Cell{0, 1, 0} && grid[6] == Cell{0, 0, 1} && grid[11] == Cell{-2, 1, 1}, __LINE__);
    check(!plan_pattern(-2, 1, 2, false, {35, 3}).count, __LINE__);
    const auto limited = plan_pattern(4, 3, 1, true, {10, 1, 4});
    check(!limited.count && limited.end_u == 4 && limited.end_v == 0, __LINE__);
    check(!plan_pattern(0, 0, 0, false, {1}).count, __LINE__);
    check(!plan_pattern(0, 0, 1, false, {1, 0}).count, __LINE__);
    check(!plan_pattern(INT32_MIN, INT32_MAX, INT32_MAX, false, {INT32_MAX}).count, __LINE__);
    return failures != 0;
}
