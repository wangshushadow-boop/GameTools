#include <gametools/planet/grid.hpp>
#include <gametools/planet/sampling.hpp>
#include <gametools/planet/slope.hpp>
#include <cmath>

int main() {
    using namespace gametools::planet;
    const auto grid = SphereGrid::build(2);
    if (!grid) return 1;

    // 从顶点上的连续量插值。这里用方向的 Y 分量代表纬度变化。
    const auto sample = grid->locate({1, 0, 2});
    if (!sample) return 1;
    const auto face = grid->triangles()[sample->triangle];
    double value = 0;
    for (int i = 0; i < 3; ++i) {
        value += sample->weights[i] * grid->directions()[face[i]][1];
    }
    if (std::abs(value) >= 1e-12) return 1;

    // 在采样面上抬高一个顶点，沿最陡下降边走到相邻低地。
    std::vector<double> heights(grid->directions().size());
    heights[face[0]] = 5;
    const auto slopes = vertex_slopes(*grid, 100, heights);
    if (!slopes) return 1;
    const auto& descent = (*slopes)[face[0]].downhill;
    if (!descent || heights[descent->neighbor] != 0 ||
        std::abs(descent->length_m * descent->grade - 5) > 1e-12) return 1;

    // 按权重和票号依次试选顶点，实际采用后才占用该方向。
    const WeightedSite sites[]{{face[0], 23, 2}, {face[1], 7, 1}, {face[2], 15, 0}};
    const auto order = weighted_order(sites);
    if (!order) return 1;
    std::vector<Point> occupied;
    for (auto id : *order) {
        const auto direction = grid->directions()[id];
        const auto clear = meets_spacing(direction, occupied, 100, 10);
        if (!clear) return 1;
        if (*clear) occupied.push_back(direction);
    }
    return occupied.size() == 2 ? 0 : 1;
}
