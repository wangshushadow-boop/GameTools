#include <gametools/planet/grid.hpp>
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
    return std::abs(value) < 1e-12 ? 0 : 1;
}
