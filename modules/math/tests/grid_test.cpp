#include <gametools/math/grid.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::math;

namespace {

// 在固定区域穷举，以块中心到球心的轴距减去半边长，独立对照范围、顺序和距离。
std::vector<GridHit> scan(std::array<double, 3> center, double radius) {
    std::vector<GridHit> result;
    for (int x = -5; x <= 5; ++x)
        for (int y = -5; y <= 5; ++y)
            for (int z = -5; z <= 5; ++z) {
                const GridKey key{x, y, z};
                double squared = 0;
                for (int d = 0; d < 3; ++d) {
                    const double middle = (static_cast<double>(key[d]) + .5) * 24;
                    const double gap = std::max(std::abs(middle - center[d]) - 12, 0.);
                    squared += gap * gap;
                }
                if (squared <= radius * radius) result.push_back({key, squared});
            }
    return result;
}

} // namespace

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "grid_test.cpp:%d\n", line);
            ++failures;
        }
    };

    const GridRange bounds{{-2, -1, -1}, {0, 1, 0}};
    check(grid_range({{-24, -23, 0}, {0, 24, 0}}, 24) == bounds, __LINE__);
    check(bounds.cell_count(18) == 18 && !bounds.cell_count(17), __LINE__);
    check(!GridRange{{}, {}}.cell_count(0) && GridRange{{1,0,0}, {}}.cell_count(0) == 0, __LINE__);
    check(GridRange{{0,0,1}, {1,2,0}}.cell_count(0) == 0, __LINE__);
    const GridRange extreme{{INT64_MIN, 0, 0}, {INT64_MAX, 0, 0}};
    check(!extreme.cell_count(std::numeric_limits<std::size_t>::max()), __LINE__);
    // 小数边长的格面按键乘以边长确定，格面两侧不能因除法舍入而合并。
    const double face = 3 * .1;
    const std::array<double, 3> point{std::nextafter(face, 0.), face, std::nextafter(face, 1.)};
    check(grid_range({point, point}, .1) == GridRange{{2, 2, 3}, {2, 3, 3}}, __LINE__);
    // 1 - 0.7 略大于 0.3，但格面到球心的距离 1 - 0.3 恰为 0.7。
    check(grid_range({{1, 1, 1}, {1, 1, 1}}, .3, .7) ==
          GridRange{{0, 0, 0}, {5, 5, 5}}, __LINE__);

    std::vector<GridHit> hits;
    for (double x : {-24.25, -24., -23., -.25, 0., 1., 3., 24.}) {
        for (double y : {-4., 0., 4.}) {
            for (double z : {0., 12.}) {
                const std::array<double, 3> center{x, y, z};
                for (double radius : {0., 1., 5., 12., 13., 24., 48.}) {
                    check(query_grid_sphere(center, radius, 24, 216, hits) &&
                          hits == scan(center, radius), __LINE__);
                }
            }
        }
    }

    // 27 个候选中仅中心块和六个面邻块命中。拒绝时保留上一批完整结果。
    check(query_grid_sphere({12, 12, 12}, 12, 24, 27, hits) && hits.size() == 7, __LINE__);
    const auto before = hits;
    check(!query_grid_sphere({12, 12, 12}, 12, 24, 26, hits), __LINE__);
    check(!query_grid_sphere({}, 0, 24, 0, hits), __LINE__);
    check(!query_grid_sphere({}, 1e9, 1, std::numeric_limits<std::size_t>::max(), hits), __LINE__);
    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    for (double bad : {-1., inf, nan}) {
        check(!grid_range({{}, {}}, bad), __LINE__);
        check(!grid_range({{}, {}}, 24, bad), __LINE__);
        check(!query_grid_sphere({}, bad, 24, 8, hits), __LINE__);
    }
    check(!grid_range({{}, {}}, 0) && !grid_range({{1, 0, 0}, {}}, 24), __LINE__);
    check(!query_grid_sphere({0, nan, 0}, 0, 24, 8, hits), __LINE__);
    check(!query_grid_sphere({0, 0, inf}, 1, 24, 8, hits), __LINE__);
    check(!query_grid_sphere({1e30, 0, 0}, 0, 1, 8, hits), __LINE__);
    check(!query_grid_sphere({}, 1e200, 1e200, 64, hits), __LINE__);
    check(!query_grid_sphere({}, 1e-200, 1e-200, 64, hits), __LINE__);
    check(hits == before, __LINE__);
    // 微小爆炸仍能挖去穿过的格子。相切不切除，边格只保留材料内的部分。
    const Aabb stock{{-1,-1,-1}, {1,1,1}};
    const auto hole = sphere_grid_boxes(stock,{},.1,1,8);
    check(hole && hole->size() == 1 && hole->front().volume() == 8, __LINE__);
    const auto tangent = sphere_grid_boxes(stock,{2,0,0},1,1,8);
    check(tangent && tangent->empty(), __LINE__);
    const auto end = sphere_grid_boxes({{0,0,0},{1,1,1.5}},{.5,.5,1.4},.2,1,1);
    check(end && end->size() == 1 && end->front().volume() == .5, __LINE__);
    check(!sphere_grid_boxes(stock,{},1,1,7) && !sphere_grid_boxes(stock,{},0,1,8), __LINE__);
    return failures ? 1 : 0;
}
