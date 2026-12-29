#include <gametools/building/rigid.hpp>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <numbers>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "poses_test.cpp:%d\n", line); ++failures; }
    };
    constexpr std::array<std::uint8_t, 24> order{
        0,2,5,1,3,4,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23};
    constexpr std::array cube{PoseMember{{}, {10, 10, 10}}};
    constexpr std::array rod{PoseMember{{}, {10, 10, 50}}};
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double h = std::numbers::sqrt2 / 2;

    const auto mask = [&](const auto& parts) { return distinct_poses(parts, order, .001); };
    check(mask(cube) == 1, __LINE__);
    check(mask(rod) == (1u | 1u << 2 | 1u << 5), __LINE__);
    auto directed = rod;
    directed[0].directed = true;
    check(std::popcount(mask(directed)) == 6, __LINE__);

    std::array plate{rod[0], rod[0], rod[0]};
    for (int i = 0; i < 3; ++i) plate[i].pose = {{50, 20. * i, 10}, {0, h, 0, h}};
    check(std::popcount(mask(plate)) == 6, __LINE__);
    auto shifted = plate;
    for (auto& part : shifted) {
        part.pose.center[0] += 80;
        part.pose.center[1] -= 15;
        part.pose.center[2] += 7;
    }
    check(mask(shifted) == mask(plate), __LINE__);
    plate[0].kind = 1;
    check(std::popcount(mask(plate)) == 12, __LINE__);
    plate[0].directed = true;
    check(std::popcount(mask(plate)) == 24, __LINE__);

    auto repeated = order;
    repeated.back() = 0;
    auto incomplete = order;
    incomplete[3] = 24;
    check(!distinct_poses(rod, repeated, .001) && !distinct_poses({}, order, .001) &&
          !distinct_poses(rod, order, 0) && !distinct_poses(rod, incomplete, .001) &&
          !distinct_poses(rod, order, nan), __LINE__);
    auto broken = rod;
    broken[0].half[2] = nan;
    check(!distinct_poses(broken, order, .001), __LINE__);

    // 调用方顺序决定代表姿态。把立方体的第二朝向放到最前，只保留该位。
    auto reversed = order;
    std::swap(reversed[0], reversed[1]);
    check(distinct_poses(cube, reversed, .001) == (1u << 2), __LINE__);
    return failures != 0;
}
