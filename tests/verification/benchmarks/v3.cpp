#include "benchmark.hpp"
#include <gametools/voxel/components.hpp>
#include <cstddef>
#include <cstdio>
#include <numeric>
#include <vector>

int main() {
    using namespace gametools::voxel;
    constexpr Region region{{-8,-8,-8}, {16,16,16}};
    constexpr std::size_t count = 4096;
    std::printf("region=[-8,7]^3 cells=%zu warmup=%d samples=%d\n", count, benchmark::warmup, benchmark::samples);

    // 根据已知形状直接给出期望标签与片大小，无需再次运行连通性算法。
    enum class Shape { Solid, Neck, Cut, Checker, Empty };
    struct Workload {
        const char* name;
        Shape shape;
        std::vector<std::size_t> sizes;
    };
    const Workload cases[] = {
        {"solid", Shape::Solid, {4096}},
        {"neck", Shape::Neck, {3841}},
        {"cut", Shape::Cut, {2048,1792}},
        {"checkerboard", Shape::Checker, std::vector<std::size_t>(2048, 1)},
        {"empty", Shape::Empty, {}}
    };
    for (const auto& workload : cases) {
        std::vector<MaterialId> materials(count);
        std::vector<std::size_t> labels(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto x = static_cast<int>(i % 16) - 8;
            const auto y = static_cast<int>(i / 16 % 16) - 8;
            const auto z = static_cast<int>(i / 256) - 8;
            switch (workload.shape) {
                case Shape::Solid: labels[i] = 1; break;
                case Shape::Neck: labels[i] = x != 0 || (y == 0 && z == 0); break;
                case Shape::Cut: labels[i] = x < 0 ? 1 : x > 0 ? 2 : 0; break;
                case Shape::Checker:
                    // X 轴连续两格恰有一格实心，编号按线性下标递增。
                    if ((x + y + z) % 2 == 0) labels[i] = i / 2 + 1;
                    break;
                case Shape::Empty: break;
            }
            if (labels[i]) materials[i] = static_cast<MaterialId>(i + 1);
        }
        const auto before = materials;
        const auto run = [&] { return label_components(region, materials, RegionCoverage::Complete); };
        const auto correct = [&](const ComponentResult& result) {
            return result.status == ComponentStatus::Success && result.labels == labels &&
                   result.sizes == workload.sizes && materials == before;
        };
        benchmark::Measurement m{};
        if (int error = benchmark::measure(m, run, correct)) return error;
        const auto solid = std::accumulate(workload.sizes.begin(), workload.sizes.end(), std::size_t{0});
        std::printf("workload=%s solid=%zu components=%zu median_us=%.3f p95_us=%.3f new_per_sample=%zu temporary_per_sample=%zu\n",
                    workload.name, solid, workload.sizes.size(), m.median_us, m.p95_us, m.allocations, m.temporary);
    }
}
