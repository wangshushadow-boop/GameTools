#include <gametools/planet/drainage.hpp>
#include <gametools/planet/slope.hpp>
#include <gametools/terrain/hydrology.hpp>
#include <gametools/terrain/soil.hpp>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

int main() {
    using namespace gametools;
    constexpr double radius = 100;
    const auto grid = planet::SphereGrid::build(1);
    if (!grid) return 1;
    const auto points = grid->directions();
    const auto areas = planet::vertex_areas(*grid, radius);
    std::vector<double> heights;
    for (auto p : points) heights.push_back(10 * p[1]);
    const auto slopes = planet::vertex_slopes(*grid, radius, heights);
    if (!areas || !slopes) return 1;

    // 用真实下降边搬运表土。地表与土厚同升同降，基岩面不动。
    std::vector<terrain::SoilCell> soil(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        soil[i] = {(*areas)[i], heights[i], 1.};
        if (const auto& edge = (*slopes)[i].downhill)
            soil[i].downhill = terrain::SoilDescent{edge->neighbor, edge->grade};
    }
    const auto delta = terrain::soil_deltas(soil, {.04, 1., .2, 2., -12., 12.});
    if (!delta) return 1;

    // 每平方米产流一升，按搬运后的毫米高程选最低出口。
    std::vector<planet::Catchment> cells(points.size());
    std::uint32_t outlet = 0;
    for (std::uint32_t i = 0; i < points.size(); ++i) {
        heights[i] += (*delta)[i];
        soil[i].soil_m += (*delta)[i];
        cells[i] = {static_cast<std::int32_t>(std::round(heights[i] * 1000)), false,
                    std::llround((*areas)[i]), (*areas)[i]};
        if (cells[i].height_mm < cells[outlet].height_mm) outlet = i;
    }
    const auto flows = planet::drainage(*grid, cells, outlet);
    const auto surface = planet::vertex_slopes(*grid, radius, heights);
    if (!flows || !surface || std::abs((*flows)[outlet].area_m2 - 4 * std::numbers::pi * radius * radius) > 1e-8)
        return 1;

    // 湿度用局部坡度，河槽用真实的下游坡降。填洼顺序只决定流向。
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& flow = (*flows)[i];
        const auto wet = terrain::topographic_wetness(cells[i].area_m2, flow.area_m2,
                                                     (*surface)[i].max_grade, {.01, 4., 10.});
        if (!wet) return 1;
        if (!flow.downstream) continue;
        const auto j = *flow.downstream;
        const auto length = planet::arc_length(points[i], points[j], radius);
        if (!length || *length <= 0) return 1;
        const double grade = (heights[i] - heights[j]) / *length;
        const auto cut = terrain::river_incision(flow.liters / 5000., grade, {.2, 2., 1., .5, 1.});
        if (!cut) return 1;
    }
}
