#include <gametools/terrain/field.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::terrain;

// 八个相邻区块共享 (-24,0,0)。直洞的插值带先恰好接触共享面，再退至面外。
// 将按区块筛选后的结果与不使用包围盒、直接计算轴向胶囊的结果逐点对照。
static bool check_corner(double axis_x, Brush brush) {
    const Point axis[] = {{axis_x, 0, -4}, {axis_x, 0, 4}};
    const BrushRange range{2.5, 1.75};
    const auto box = brush_bounds(axis, range);
    if (!box) return false;
    for (int block = 0; block < 8; ++block) {
        const Point lo{block & 1 ? -24. : -48., block & 2 ? 0. : -24., block & 4 ? 0. : -24.};
        bool intersects = true;
        for (int k = 0; k < 3; ++k)
            intersects &= lo[k] <= box->max[k] && lo[k] + 24 >= box->min[k];
        for (int x = 0; x <= 24; ++x)
        for (int y = 0; y <= 24; ++y)
        for (int z = 0; z <= 24; ++z) {
            const Point p{lo[0] + x, lo[1] + y, lo[2] + z};
            const double before = brush == Brush::Dig ? -6. : 6.;
            double actual = before;
            if (intersects) {
                const auto hit = closest_on_path(p, axis);
                if (!hit) return false;
                const auto result = apply_brush(before, hit->distance, range, brush);
                if (!result) return false;
                actual = *result;
            }
            const double dx = p[0] - axis_x, dz = std::max(0., std::abs(p[2]) - 4.);
            const double d2 = dx * dx + p[1] * p[1] + dz * dz;
            const double expected = d2 > 4.25 * 4.25 ? before :
                (brush == Brush::Dig ? 2.5 - std::sqrt(d2) : std::sqrt(d2) - 2.5);
            if (std::abs(expected - actual) > 1e-12) return false;
        }
    }
    return true;
}

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "field_test.cpp:%d\n", line);
            ++failures;
        }
    };
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    const Point p{-24, 3, 0};
    for (const auto brush : {Brush::Dig, Brush::Fill}) {
        check(check_corner(-28.25, brush), __LINE__);
        check(check_corner(-28.5, brush), __LINE__);
    }

    check(falloff(0, 4) == 1 && falloff(2, 4, -8) == -4, __LINE__);
    check(falloff(4, 4) == 0 && falloff(5, 4) == 0, __LINE__);
    check(!falloff(-1, 4) && !falloff(0, 0) && !falloff(0, 1, nan), __LINE__);

    check(shell_density({}, 100, 5) == -100, __LINE__);
    check(shell_density({0, 105, 0}, 100, 5) == 0, __LINE__);
    check(shell_density({0, 105, 0}, 100, -5) == 10, __LINE__);
    check(!shell_density(p, 0, 1) && !shell_density(p, 100, -100), __LINE__);
    check(!shell_density({nan, 0, 0}, 100, 0), __LINE__);
    const auto rock = shell_density({-24, 0, 0}, 30, 0);
    if (!rock || *rock >= 0) return 1;
    const BrushRange range{2, 1.75};
    const auto cave = apply_brush(*rock, 0, range, Brush::Dig);
    check(cave && *cave == 2 && apply_brush(*cave, 0, range, Brush::Fill) == -2, __LINE__);
    check(apply_brush(*rock, 2, range, Brush::Dig) == 0, __LINE__);
    check(apply_brush(-5, 2.25, range, Brush::Dig) == -.25, __LINE__);
    check(apply_brush(-5, 3.75, range, Brush::Dig) == -1.75, __LINE__);
    check(apply_brush(-5, 4, range, Brush::Dig) == -5, __LINE__);
    check(apply_brush(5, 3.75, range, Brush::Fill) == 1.75, __LINE__);
    check(apply_brush(5, 4, range, Brush::Fill) == 5, __LINE__);
    check(apply_brush(-5, 2.25, {2, 0}, Brush::Dig) == -5, __LINE__);
    check(!apply_brush(*rock, -1, range, Brush::Dig) && !apply_brush(*rock, 1, {0, 1}, Brush::Fill), __LINE__);
    check(!apply_brush(*rock, 7, range, static_cast<Brush>(7)), __LINE__);
    check(!apply_brush(*rock, 7, {1, nan}, Brush::Dig), __LINE__);

    const Point tunnel[] = {{-27, 0, 0}, {-21, 0, 0}};
    const auto box = brush_bounds(tunnel, range);
    check(box && box->min[0] <= -30.75 && box->max[0] >= -17.25 &&
          box->max[0] < -17 && box->max[1] >= 3.75, __LINE__);
    check(!brush_bounds({}, range) && !brush_bounds(tunnel, {1, -1}), __LINE__);
    const Point invalid[] = {p, {nan, 0, 1}};
    check(!brush_bounds(invalid, range), __LINE__);
    return failures == 0 ? 0 : 1;
}
