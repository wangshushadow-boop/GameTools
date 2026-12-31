#include <gametools/planet/grid.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace gametools::planet;

int main() {
    if (SphereGrid::build(SphereGrid::max_subdivisions + 1)) return 1;
    for (unsigned level = 0; level <= SphereGrid::max_subdivisions; ++level) {
        const auto grid = SphereGrid::build(level);
        const auto copy = SphereGrid::build(level);
        if (!grid || !copy) return 1;
        const auto points = grid->directions();
        const auto faces = grid->triangles();
        const unsigned factor = 1u << (2 * level);
        if (points.size() != 10 * factor + 2 || faces.size() != 20 * factor) return 1;
        if (!std::ranges::equal(points, copy->directions()) ||
            !std::ranges::equal(faces, copy->triangles())) return 1;
        if (grid->locate({}) || grid->locate({0, std::numeric_limits<double>::infinity(), 1}) ||
            !grid->neighbors(points.size()).empty()) return 1;

        double longest = 0;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto ring = grid->neighbors(i);
            if (ring.size() != (i < 12 ? 5 : 6) || !std::ranges::is_sorted(ring) ||
                std::ranges::adjacent_find(ring) != ring.end()) return 1;
            for (const auto j : ring) {
                if (j == i || !std::ranges::binary_search(grid->neighbors(j), i)) return 1;
                longest = std::max(longest, std::hypot(points[i][0] - points[j][0],
                    points[i][1] - points[j][1], points[i][2] - points[j][2]));
            }
            const auto sample = grid->locate(points[i]);
            if (!sample || sample->triangle >= faces.size()) return 1;
            const auto face = faces[sample->triangle];
            for (int k = 0; k < 3; ++k) {
                if (std::abs(sample->weights[k] - (face[k] == i ? 1. : 0.)) > 1e-12) return 1;
            }
        }
        if (std::abs(grid->max_chord() - longest) > 1.e-14) return 1;

        // 取各面的第一条边，检查共边中点的面号与两个共用顶点的权重。
        for (std::size_t i = 0; i < faces.size(); ++i) {
            // 从已知权重构造面内方向，反查应得到原面和原权重。
            Point inside{};
            constexpr Point weights{.125, .25, .625};
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k)
                    inside[k] += points[faces[i][j]][k] * weights[j];
            const auto interior = grid->locate(inside);
            if (!interior || interior->triangle != i) return 1;
            for (int k = 0; k < 3; ++k)
                if (std::abs(interior->weights[k] - weights[k]) > 1e-12) return 1;

            const auto a = faces[i][0], b = faces[i][1];
            Point middle{};
            for (int k = 0; k < 3; ++k) middle[k] = points[a][k] + points[b][k];
            const auto sample = grid->locate(middle);
            if (!sample || sample->triangle > i) return 1;
            const auto face = faces[sample->triangle];
            for (int k = 0; k < 3; ++k) {
                const double expected = face[k] == a || face[k] == b ? 0.5 : 0.;
                if (std::abs(sample->weights[k] - expected) > 1e-12) return 1;
            }
        }
    }
    return 0;
}
