#include "benchmark.hpp"
#include <gametools/destruction/support.hpp>
#include <gametools/voxel/components.hpp>
#include <array>
#include <cstddef>
#include <cstdio>
#include <span>
#include <vector>

int main() {
    using namespace gametools::voxel;
    using namespace gametools::destruction;
    constexpr Region region{{-2,0,0}, {5,3,1}};
    constexpr std::array<CellEdit, 3> cut{CellEdit{{0,0,0},0}, CellEdit{{0,1,0},0}, CellEdit{{0,2,0},0}};
    std::array<MaterialId, 15> materials{};
    struct Result {
        EditResult edit{EditStatus::InvalidInput};
        ComponentResult pieces{ComponentStatus::InvalidInput};
        SupportResult support{SupportStatus::InvalidInput, {}};
    };
    const auto run = [&] {
        Result r;
        r.edit = apply_edits(region, materials, cut, 16);
        if (r.edit.status != EditStatus::Success) return r;
        r.pieces = label_components(region, materials, RegionCoverage::Complete);
        if (r.pieces.status != ComponentStatus::Success || r.pieces.labels.size() != materials.size()
            || r.pieces.sizes.size() > materials.size()) return r;

        // 仅当前快照内使用的节点映射。挂件 900 没有自己的锚点，依赖右片的显式连接。
        constexpr NodeId hanger = 900;
        std::array<NodeId, 16> nodes{};
        const auto count = r.pieces.sizes.size();
        for (std::size_t i = 0; i < count; ++i) nodes[i] = 101 + i;
        nodes[count] = hanger;
        const auto anchor = r.pieces.labels[0]; // (-2,0,0)
        const auto contact = r.pieces.labels[9]; // (2,1,0)
        if (!anchor || !contact || anchor > count || contact > count) return r;
        const std::array<NodeId, 1> anchors{nodes[anchor - 1]};
        const std::array<Connection, 1> joints{Connection{1, nodes[contact - 1], hanger}};
        r.support = analyze_support(std::span(nodes).first(count + 1), anchors, joints);
        return r;
    };

    const std::array<MaterialId, 15> expected{7,7,0,7,7, 7,7,0,7,7, 7,7,0,7,7};
    const std::vector<CellChange> changes{{{0,0,0},7,0}, {{0,1,0},7,0}, {{0,2,0},7,0}};
    const std::vector<Coord> changed{{0,0,0}};
    const std::vector<Coord> refresh{{-1,0,0}, {0,-1,0}, {0,0,-1}, {0,0,0}};
    const std::vector<std::size_t> labels{1,1,0,2,2, 1,1,0,2,2, 1,1,0,2,2};
    const std::vector<std::size_t> sizes{6,6};
    const std::vector<std::vector<NodeId>> groups{{102,900}};
    const auto correct = [&](const Result& r) {
        return materials == expected && r.edit.status == EditStatus::Success &&
               r.edit.changes == changes && r.edit.chunks.changed == changed && r.edit.chunks.refresh == refresh &&
               r.pieces.status == ComponentStatus::Success && r.pieces.labels == labels && r.pieces.sizes == sizes &&
               r.support.status == SupportStatus::Success && r.support.detached_groups == groups;
    };
    benchmark::Measurement m{};
    if (int error = benchmark::measure(m, run, correct, [&] { materials.fill(7); })) return error;
    std::printf("workload=cut_wall cells=15 edits=3 pieces=2 nodes=3 joints=1 warmup=%d samples=%d "
                "median_us=%.3f p95_us=%.3f new_per_sample=%zu temporary_per_sample=%zu\n",
                benchmark::warmup, benchmark::samples, m.median_us, m.p95_us, m.allocations, m.temporary);
}
