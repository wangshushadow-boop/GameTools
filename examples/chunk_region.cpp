#include <gametools/math/grid.hpp>
#include <gametools/voxel/chunk.hpp>

int main() {
    using namespace gametools;
    // 格距 1 米。观察点离 X = -24 的共享面 1 米，且落在 Y、Z 两个共享面上。
    constexpr voxel::Coord sample{-23, 0, 0};
    std::vector<math::GridHit> hits;
    if (!math::query_grid_sphere({-23, 0, 0}, 1, 24, 8, hits) || hits.size() != 8) return 1;

    // 外扩一层法线采样后，同一格点也会影响左侧四块。
    const auto dirty = voxel::chunks_for_sample(sample, 24, 1);
    if (dirty != voxel::CoordRange{{-2, -1, -1}, {-1, 0, 0}}) return 2;
    for (const auto& hit : hits) {
        const auto samples = voxel::chunk_samples(hit.key, 24, 1);
        if (!samples) return 3;
        for (int d = 0; d < 3; ++d) {
            if (sample[d] < samples->min[d] || sample[d] > samples->max[d]) return 4;
        }
    }
    return 0;
}
