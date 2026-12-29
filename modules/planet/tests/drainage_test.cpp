#include <gametools/planet/drainage.hpp>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <numeric>

using namespace gametools::planet;

int main() {
    const auto grid = *SphereGrid::build(0);
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "drainage_test.cpp:%d\n", line); ++failures; }
    };
    using Limits = std::numeric_limits<double>;
    for (double r : {0., -1., Limits::infinity(), Limits::quiet_NaN(), Limits::min(), Limits::max()})
        check(!vertex_areas(grid, r), __LINE__);
    const auto areas = vertex_areas(grid, 3.);
    if (!areas || areas->size() != 12) return 1;
    for (double a : *areas) check(std::abs(a - 3 * std::numbers::pi) < 1e-12, __LINE__);
    const auto fine = vertex_areas(*SphereGrid::build(4), 90.5);
    check(fine && std::abs(std::accumulate(fine->begin(), fine->end(), 0.) -
                           4 * std::numbers::pi * 90.5 * 90.5) < 1e-7, __LINE__);

    std::vector<Catchment> cells(12, Catchment{0, false, 1, 1.});
    const auto flat = drainage(grid, cells, 0);
    check(flat && !(*flat)[0].downstream && (*flat)[0].liters == 12 && (*flat)[0].area_m2 == 12. &&
          (*flat)[9].downstream == 1 && (*flat)[2].downstream == 4, __LINE__);
    // 9 不产流时，仍应将全部本地面积经 1 计入出口。
    cells[9] = {0, false, 0, 2.5};
    const auto dry = drainage(grid, cells, 0);
    check(flat && dry && (*dry)[1].area_m2 == (*flat)[1].area_m2 + 1.5 &&
          (*dry)[0].liters == 11 && (*dry)[0].area_m2 == 13.5, __LINE__);
    cells[9] = {0, false, 1, 1.};
    // 1、5 均可接收 9 的来水。标记 1 只外排后，9 应流向 5，1 自己的水仍流入 0。
    cells[1].outflow_only = true;
    cells[1].height_mm = INT32_MIN;
    const auto limited = drainage(grid, cells, 0);
    check(limited && (*limited)[9].downstream == 5 && (*limited)[1].liters == 1 && (*limited)[1].area_m2 == 1. &&
          (*limited)[1].downstream == 0 && (*limited)[0].liters == 12, __LINE__);
    check(!drainage(grid, cells, 1) && !drainage(grid, cells, 12) && !drainage(grid, {}, 0), __LINE__);
    for (auto i : grid.neighbors(0)) cells[i].outflow_only = true;
    check(!drainage(grid, cells, 0), __LINE__);
    for (auto& cell : cells) cell.outflow_only = true;
    cells[0] = {INT32_MAX, false, INT64_MAX - 11, 1.};
    const auto layered = drainage(grid, cells, 0);
    check(layered && (*layered)[2].downstream == 10 && (*layered)[0].liters == INT64_MAX, __LINE__);
    ++cells[0].runoff_l;
    check(!drainage(grid, cells, 0) && cells[0].runoff_l == INT64_MAX - 10, __LINE__);
    cells[0].runoff_l = -1;
    check(!drainage(grid, cells, 0), __LINE__);
    cells[0].runoff_l = 0;
    for (double area : {0., -1., Limits::infinity(), Limits::quiet_NaN()}) {
        cells[9].area_m2 = area;
        check(!drainage(grid, cells, 0), __LINE__);
    }
    cells[0].area_m2 = cells[9].area_m2 = Limits::max();
    check(!drainage(grid, cells, 0) && cells[0].area_m2 == Limits::max(), __LINE__);
    return failures != 0;
}
