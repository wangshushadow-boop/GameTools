#include <gametools/math/geometry.hpp>
#include <array>
#include <cstdio>
#include <limits>

using namespace gametools::math;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "geometry_test.cpp:%d\n", line);
            ++failures;
        }
    };
    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    const Aabb box{{0, 0, 0}, {2, 2, 2}};
    const Aabb original = box;
    const Aabb point{box.max, box.max};
    const Aabb inverted{{0, 1, 0}, {1, 0, 1}};
    check(box.valid() && point.valid() && box.intersects(point), __LINE__);
    check(!box.intersects({{0, 0, 3}, {2, 2, 4}}), __LINE__);
    check(!inverted.valid() && !Aabb{{0, 0, 0}, {1, inf, 1}}.valid(), __LINE__);
    check(!box.intersects(inverted) && !inverted.intersects(box), __LINE__);

    const Aabb other{{-1, .5, 1.5}, {1, 3, 4}};
    const Aabb original_other = other;
    const Aabb expected{{0, .5, 1.5}, {1, 2, 2}};
    const auto overlap = box.volume_intersection(other, .25);
    check(overlap && overlap->min == expected.min && overlap->max == expected.max, __LINE__);
    check(!box.volume_intersection(other, .5), __LINE__);
    check(!box.volume_intersection({{2, 0, 0}, {3, 2, 2}}), __LINE__);
    check(!box.volume_intersection(inverted) && !inverted.volume_intersection(box), __LINE__);
    check(!box.volume_intersection(other, -1) && !box.volume_intersection(other, nan), __LINE__);
    check(other.min == original_other.min && other.max == original_other.max, __LINE__);

    check(box.distance_squared({1, 2, 0}) == 0 && box.distance_squared({-1, 4, -2}) == 9, __LINE__);
    check(box.distance_squared({0, nan, 0}) == inf && inverted.distance_squared({}) == inf, __LINE__);
    check(box.min == original.min && box.max == original.max, __LINE__);

    // 球心在端点之外，首个接触点仍可恰好落在闭线段末端。
    const std::array<double, 3> axis{1, 0, 0};
    check(segment_sphere_entry({7, 3, 0}, axis, 3, 5) == 3, __LINE__);
    check(!segment_sphere_entry({7, 3, 0}, axis, 2, 5), __LINE__);
    check(segment_sphere_entry({0, -4, 0}, {0, -1, 0}, 6, 2) == 2, __LINE__);
    check(segment_sphere_entry({5, 0, 3}, axis, 6, 3) == 5, __LINE__);
    check(segment_sphere_entry({-.5, 0, 0}, axis, 0, 1) == 0, __LINE__);
    check(segment_sphere_entry({1, 0, 0}, axis, 1, 0) == 1, __LINE__);
    check(!segment_sphere_entry({-.75, .875, 0}, axis, 1, 1), __LINE__);
    check(!segment_sphere_entry({1, 0, 2}, axis, 1, 1), __LINE__);
    check(!segment_sphere_entry({}, {}, 1, 1) && !segment_sphere_entry({nan, 0, 0}, axis, 1, 1), __LINE__);
    check(!segment_sphere_entry({}, axis, -1, 1) && !segment_sphere_entry({}, axis, 1, -1), __LINE__);
    check(!segment_sphere_entry({}, axis, inf, 1) && !segment_sphere_entry({}, axis, 1, inf), __LINE__);
    return failures != 0;
}
