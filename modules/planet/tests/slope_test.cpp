#include <gametools/planet/slope.hpp>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::planet;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "slope_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const auto near = [](double a, double b) { return std::abs(a - b) < 1e-12; };
    const auto grid = SphereGrid::build(1);
    if (!grid) return 1;
    std::vector<double> heights(grid->directions().size(), 2.);
    const auto flat = vertex_slopes(*grid, 100, heights);
    if (!flat || flat->size() != heights.size()) return 1;
    for (const auto& slope : *flat)
        check(slope.max_grade == 0 && !slope.downhill, __LINE__);

    // 正二十面体共边两端的单位向量点积为 1/√5。一级细分把原边短弧对半分。
    const double length = 50 * std::acos(1 / std::sqrt(5.));
    const auto mid = grid->neighbors(0).front();
    heights[0] = 7;
    const auto peak = vertex_slopes(*grid, 100, heights);
    if (!peak || !(*peak)[0].downhill) return 1;
    const auto edge = *(*peak)[0].downhill;
    check(edge.neighbor == mid && near(edge.length_m, length) && near(edge.grade, 5 / length), __LINE__);
    check(!(*peak)[mid].downhill && near((*peak)[mid].max_grade, 5 / length), __LINE__);

    // 六邻点中，上坡最陡，最低点的边却较长。下降方向应选更陡的短边。
    const auto ring = grid->neighbors(mid);
    if (ring.size() != 6) return 1;
    heights[0] = 1;
    heights[ring[1]] = 6;
    heights[ring.back()] = .95;
    const auto before = heights;
    for (double scale : {1., 2.}) {
        const auto slopes = vertex_slopes(*grid, 100 * scale, heights);
        if (!slopes) return 1;
        const auto& slope = (*slopes)[mid];
        check(near(slope.max_grade, 4 / (length * scale)), __LINE__);
        check(slope.downhill && slope.downhill->neighbor == 0 &&
              near(slope.downhill->grade, 1 / (length * scale)) &&
              near(slope.downhill->length_m, length * scale), __LINE__);
    }
    check(heights == before, __LINE__);

    using Limits = std::numeric_limits<double>;
    for (double radius : {0., -1., Limits::infinity(), Limits::quiet_NaN()})
        check(!vertex_slopes(*grid, radius, heights), __LINE__);
    check(!vertex_slopes(*grid, 100, {}), __LINE__);
    check(!vertex_slopes(*grid, 100, std::span(heights).first(heights.size() - 1)), __LINE__);
    heights.back() = Limits::quiet_NaN();
    check(!vertex_slopes(*grid, 100, heights) && std::isnan(heights.back()), __LINE__);
    heights.back() = Limits::max();
    heights[grid->neighbors(heights.size() - 1).front()] = -Limits::max();
    check(!vertex_slopes(*grid, 100, heights) && heights.back() == Limits::max(), __LINE__);
    return failures != 0;
}
