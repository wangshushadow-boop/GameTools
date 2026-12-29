#include <gametools/planet/slope.hpp>
#include "vector.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::planet {

std::optional<std::vector<VertexSlope>> vertex_slopes(
    const SphereGrid& grid, double radius_m, std::span<const double> heights_m) {
    const auto points = grid.directions();
    if (points.empty() || heights_m.size() != points.size() || !std::isfinite(radius_m) || radius_m <= 0)
        return std::nullopt;
    for (double h : heights_m)
        if (!std::isfinite(h)) return std::nullopt;

    std::vector<VertexSlope> slopes(points.size());
    for (std::uint32_t i = 0; i < points.size(); ++i) {
        for (auto j : grid.neighbors(i)) {
            if (j <= i) continue; // 每条无向边只算一次，坡度对两端相同。
            const double length_m = detail::angle(points[i], points[j]) * radius_m;
            if (!std::isfinite(length_m) || length_m <= 0) return std::nullopt;
            const double delta = heights_m[i] - heights_m[j];
            if (delta == 0) continue;
            const double grade = std::abs(delta) / length_m;
            if (!std::isfinite(grade) || grade == 0) return std::nullopt;
            slopes[i].max_grade = std::max(slopes[i].max_grade, grade);
            slopes[j].max_grade = std::max(slopes[j].max_grade, grade);

            // 两端收到的邻点均按编号升序。对称短弧的舍入误差只影响平局判断。
            auto& best = slopes[delta > 0 ? i : j].downhill;
            constexpr double tie = 256 * std::numeric_limits<double>::epsilon();
            if (!best || grade - best->grade > grade * tie)
                best = DownhillEdge{delta > 0 ? j : i, grade, length_m};
        }
    }
    return slopes;
}

} // namespace gametools::planet
