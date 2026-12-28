#include <gametools/math/rotation.hpp>
#include <cmath>
#include <cstdio>
#include <set>

using namespace gametools::math;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "rotation_test.cpp:%d\n", line);
            ++failures;
        }
    };
    using Point = std::array<int, 3>;
    const auto near = [](std::array<double, 3> actual, Point expected) {
        return std::abs(actual[0]-expected[0]) < 1e-12 && std::abs(actual[1]-expected[1]) < 1e-12 &&
               std::abs(actual[2]-expected[2]) < 1e-12;
    };

    // 三个不同的非零分量可以同时区分置换与符号。独立列出六面，再绕 Z 逐次转四分之一圈。
    constexpr Point faces[]{{1,2,3}, {1,-2,-3}, {3,2,-1}, {-3,2,1}, {1,-3,2}, {1,3,-2}};
    std::set<Point> seen;
    for (std::size_t face = 0; face < 6; ++face) {
        auto expected = faces[face];
        for (std::size_t yaw = 0; yaw < 4; ++yaw) {
            const auto index = yaw*6+face;
            const auto turns = face*4+yaw;
            check(orthogonal_index(turns) == index && orthogonal_turns(index) == turns, __LINE__);
            const auto point = rotate_orthogonal(index, faces[0]);
            check(point == expected && seen.insert(point).second, __LINE__);
            for (std::size_t i = 0; i < orthogonal_count; ++i) {
                const auto composed = compose_orthogonal(i,index);
                check(composed < orthogonal_count && rotate_orthogonal(composed,faces[0]) ==
                      rotate_orthogonal(i,point), __LINE__);
            }
            const auto q = orthogonal_rotation(index);
            const auto checked = rotate(q, {1,2,3});
            check(checked && near({checked->x, checked->y, checked->z}, expected), __LINE__);
            check(near(rotate_unit(q, {1,2,3}), expected), __LINE__);
            check(near(rotate_unit(multiply(conjugate(q), q), {1,2,3}), faces[0]), __LINE__);
            check(near(rotate_unit(mirror_y(q), {1,-2,3}), {expected[0],-expected[1],expected[2]}), __LINE__);
            expected = {-expected[1], expected[0], expected[2]};
        }
    }
    check(seen.size() == 24 && orthogonal_count == 24, __LINE__);
    check(orthogonal_index(24) == 0 && orthogonal_turns(24) == 0, __LINE__);
    check(near(rotate_unit(orthogonal_rotation(24), {1,2,3}), faces[0]), __LINE__);
    // 超过双精度连续整数范围仍保持格点精确。
    constexpr auto large = (1LL << 53) + 1;
    check(rotate_orthogonal(26, std::array{large,2LL,3LL}) == std::array{3LL,2LL,-large}, __LINE__);
    return failures ? 1 : 0;
}
