#include <gametools/building/anchors.hpp>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "anchors_test.cpp:%d\n", line); ++failures; }
    };
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();

    check(primary_side({2, -1, 0}) == 1 && primary_side({-3, 1, 1}) == -1, __LINE__);
    check(primary_side({1, 1, 0}) == 1 && primary_side({0, -2, -2}) == -2, __LINE__);
    check(primary_side({0, 0, 4}) == 3 && primary_side({0, 0, -4}) == -3, __LINE__);
    check(primary_side({}) == 0 && primary_side({nan, 1, 0}) == 0, __LINE__);
    check(face_normal(1) == LocalPoint{1, 0, 0} && face_normal(-2) == LocalPoint{0, -1, 0} &&
          face_normal(0) == LocalPoint{} && face_normal(4) == LocalPoint{}, __LINE__);

    const LocalPoint rod{10, 10, 50};
    const auto side = face_anchors(rod, 0, 1, 20, 1.e-8);
    check(side && side->count == 5 && side->pitch == 20 && side->first == LocalPoint{10, 0, -40}, __LINE__);
    check(side && side->at(0) == LocalPoint{10, 0, -40} && side->at(4) == LocalPoint{10, 0, 40}, __LINE__);
    check(side && side->nearest(-100) == side->first && side->nearest(0) == side->at(2) &&
          side->nearest(10) == side->at(2) && side->nearest(11) == side->at(3), __LINE__);
    // 两格正中选前一格。
    check(side && side->nearest(-30) == side->at(0) && side->nearest(-10) == side->at(1), __LINE__);
    check(side && side->nearest_if(0, [](LocalPoint p) { return p[2] != 0; }) == side->at(1) &&
          !side->nearest_if(0, [](LocalPoint) { return false; }) &&
          !side->nearest_if(nan, [](LocalPoint) { return true; }), __LINE__);

    const auto cut = face_anchors({10, 10, 40}, 15, -2, 20, 1.e-8);
    check(cut && cut->count == 4 && cut->first == LocalPoint{0, -10, -25} && cut->at(3)[2] == 35, __LINE__);
    const auto tiny = face_anchors({10, 10, 4}, 15, 2, 20, 1.e-8);
    check(tiny && tiny->count == 1 && tiny->first == LocalPoint{0, 10, 0}, __LINE__);
    const auto cap = face_anchors(rod, 0, -3, 20, 1.e-8);
    check(cap && cap->count == 1 && cap->first == LocalPoint{0, 0, -50} &&
          cap->nearest(500) == LocalPoint{0, 0, -50}, __LINE__);

    check(!face_anchors(rod, 0, 0, 20, 0) && !face_anchors(rod, 0, 4, 20, 0) &&
          !face_anchors(rod, -1, 1, 20, 0) && !face_anchors(rod, 0, 1, 0, 0) &&
          !face_anchors(rod, 0, 1, 20, -1) && !face_anchors({0, 10, 50}, 0, 1, 20, 0) &&
          !face_anchors(rod, nan, 1, 20, 0), __LINE__);
    return failures != 0;
}
