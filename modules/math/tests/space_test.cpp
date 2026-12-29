#include <gametools/math/space.hpp>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace gametools::math;

namespace {

bool near(Vec3 a, Vec3 b) {
    return std::abs(a.x - b.x) < 1e-12 && std::abs(a.y - b.y) < 1e-12 &&
           std::abs(a.z - b.z) < 1e-12;
}

} // namespace

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "space_test.cpp:%d\n", line);
            ++failures;
        }
    };
    constexpr double large = std::numeric_limits<double>::max();
    constexpr double tiny = std::numeric_limits<double>::denorm_min();
    constexpr double small = std::numeric_limits<double>::min();
    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();

    const Vec3 velocity{2, 0, 1}, gravity{0, -4, 0};
    const auto start = displacement(velocity, gravity, 0, 1);
    check(start && near(*start, {}), __LINE__);
    for (double drag : {0., tiny, 1e-15}) {
        const auto flight = displacement(velocity, gravity, 2, drag);
        check(flight && near(*flight, {4, -8, 2}), __LINE__);
    }
    const auto damped = displacement(velocity, gravity, std::log(2.), 1);
    check(damped && near(*damped, {1, 2 - 4 * std::log(2.), .5}), __LINE__);
    for (double invalid : {-1., inf, nan}) {
        check(!displacement(velocity, gravity, invalid, 1), __LINE__);
        check(!displacement(velocity, gravity, 1, invalid), __LINE__);
    }
    check(!displacement({nan, 0, 0}, gravity, 1, 0), __LINE__);
    check(!displacement(velocity, {0, inf, 0}, 1, 0), __LINE__);

    const auto unit = normalized(Vec3{3, 0, -4});
    check(unit && near(*unit, {0.6, 0, -0.8}), __LINE__);
    for (const double magnitude : {tiny, small, large}) {
        const auto v = normalized(Vec3{0, -magnitude, 0});
        check(v && near(*v, {0, -1, 0}), __LINE__);
        const auto q = normalized(Quat{magnitude, -magnitude, magnitude, magnitude});
        check(q && near({q->x, q->y, q->z}, {0.5, -0.5, 0.5}) && q->w == 0.5, __LINE__);
    }
    // 既覆盖全部分量均为次正规数，也覆盖与最小正规数混合的情况。
    const auto subnormal = normalized(Vec3{-3 * tiny, 4 * tiny, 0});
    check(subnormal && near(*subnormal, {-0.6, 0.8, 0}), __LINE__);
    const auto mixed = normalized(Vec3{small, -small / 2, 0});
    const double k = 1 / std::sqrt(5.0);
    check(mixed && near(*mixed, {2 * k, -k, 0}), __LINE__);
    const auto turn = rotate({0, tiny, 0, tiny}, {0, 0, -1});
    check(turn && near(*turn, {-1, 0, 0}), __LINE__);
    check(!normalized(Vec3{}), __LINE__);
    for (double invalid : {nan, inf, -inf}) {
        check(!normalized(Vec3{1, invalid, 0}), __LINE__);
        check(!rotate({}, {0, 0, invalid}), __LINE__);
        check(!normalized(Quat{invalid, 0, 0, 1}), __LINE__);
        check(!rotate({0, 0, 0, invalid}, {1, 0, 0}), __LINE__);
    }
    for (Quat invalid : {Quat{0, 0, 0, 0}, Quat{0, nan, 0, 1}, Quat{0, 0, 0, inf}}) {
        check(!normalized(invalid), __LINE__);
        check(!rotate(invalid, {}), __LINE__);
    }

    const Vec3 forward{0, 0, -2};
    const auto unchanged = rotate({}, forward);
    check(unchanged && near(*unchanged, forward), __LINE__);
    // 绕 +Y 正转四分之一圈，前方转向左侧。q 与 -q 表示相同旋转。
    for (Quat rotation : {Quat{0, 1, 0, 1}, Quat{0, -3, 0, -3}}) {
        const auto left = rotate(rotation, forward);
        check(left && near(*left, {-2, 0, 0}), __LINE__);
    }
    const auto zero = rotate({1, 2, 3, 4}, {});
    check(zero && near(*zero, {}), __LINE__);
    const auto flipped = rotate({1, 0, 0, 0}, {0, large, 0});
    check(flipped && flipped->y == -large, __LINE__);
    check(!rotate({0, 0, 1, 2}, {large, large, 0}), __LINE__);
    return failures ? 1 : 0;
}
