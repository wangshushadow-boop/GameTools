#include "benchmark.hpp"
#include <gametools/voxel/edit.hpp>
#include <cstddef>
#include <cstdio>
#include <numeric>
#include <vector>

int main() {
    using namespace gametools::voxel;
    constexpr Region region{{-8,-8,-8}, {16,16,16}};
    const std::vector<Coord> chunks{{-1,-1,-1}, {-1,-1,0}, {-1,0,-1}, {-1,0,0},
                                    {0,-1,-1}, {0,-1,0}, {0,0,-1}, {0,0,0}};
    const std::vector<MaterialId> empty(4096, 0);
    auto filled = empty;
    std::iota(filled.begin(), filled.end(), MaterialId{1});
    auto materials = empty;
    // 写入按 X 最快排列，材料号等于线性索引加一。返回值另按坐标字典序校验。
    std::vector<CellEdit> fill;
    for (int z = -8; z < 8; ++z)
        for (int y = -8; y < 8; ++y)
            for (int x = -8; x < 8; ++x)
                fill.push_back({{x,y,z}, filled[fill.size()]});
    auto conflicting = fill;
    conflicting.push_back({{7,7,7}, 4097});
    auto clear = fill;
    for (auto& edit : clear) edit.material = 0;
    std::printf("block_size=16 cells=%zu warmup=%d samples=%d\n", filled.size(), benchmark::warmup, benchmark::samples);
    struct Workload {
        const char* name;
        const std::vector<CellEdit>& edits;
        const std::vector<MaterialId>& before;
        const std::vector<MaterialId>& target;
        EditStatus status;
        bool preview = false;
    };
    const Workload cases[] = {
        {"fill", fill, empty, filled, EditStatus::Success},
        {"replay", fill, filled, filled, EditStatus::Success},
        {"conflict", conflicting, empty, empty, EditStatus::ConflictingWrites},
        {"plan_clear", clear, filled, empty, EditStatus::Success, true},
        {"apply_clear", clear, filled, empty, EditStatus::Success}
    };
    for (const auto& [label, edits, before, target, status, preview] : cases) {
        const auto reset = [&] { materials = before; };
        const auto run = [&] {
            return preview ? plan_edits(region, materials, edits, 16)
                           : apply_edits(region, materials, edits, 16);
        };
        const auto correct = [&](const EditResult& result) {
            if (result.status != status || materials != (preview ? before : target)) return false;
            if (before == target)
                return result.changes.empty() && result.chunks.changed.empty() && result.chunks.refresh.empty();
            if (result.changes.size() != filled.size() ||
                result.chunks.changed != chunks || result.chunks.refresh != chunks) return false;
            std::size_t i = 0;
            for (int x = -8; x < 8; ++x)
                for (int y = -8; y < 8; ++y)
                    for (int z = -8; z < 8; ++z) {
                        const auto& change = result.changes[i++];
                        const auto index = ((z + 8) * 16 + y + 8) * 16 + x + 8;
                        if (change.cell != Coord{x,y,z} || change.before != before[index] ||
                            change.after != target[index]) return false;
                    }
            return true;
        };
        benchmark::Measurement m{};
        if (int error = benchmark::measure(m, run, correct, reset)) return error;
        std::printf("workload=%s edits=%zu median_us=%.3f p95_us=%.3f new_per_sample=%zu temporary_per_sample=%zu\n",
                    label, edits.size(),
                    m.median_us, m.p95_us, m.allocations, m.temporary);
    }
}
