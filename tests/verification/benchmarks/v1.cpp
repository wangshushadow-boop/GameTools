#include "benchmark.hpp"
#include <gametools/voxel/chunk.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

namespace {
using namespace gametools::voxel;
constexpr std::int64_t size = 16;

std::vector<Coord> cube(std::int64_t first) {
    std::vector<Coord> cells;
    for (auto x = first; x < first + size; ++x)
        for (auto y = first; y < first + size; ++y)
            for (auto z = first; z < first + size; ++z)
                cells.push_back({x, y, z});
    return cells;
}

bool report(const char* label, std::size_t calls, auto run, auto check) {
    benchmark::Measurement m{};
    if (benchmark::measure(m, run, check)) return false;
    const double factor = 1000.0 / static_cast<double>(calls);
    std::printf("workload=%s calls_per_sample=%zu median_ns_per_call=%.3f p95_ns_per_call=%.3f "
                "new_per_sample=%zu temporary_per_sample=%zu\n",
                label, calls, m.median_us * factor, m.p95_us * factor, m.allocations, m.temporary);
    return true;
}
} // namespace

int main() {
    using namespace gametools::voxel;
    const auto cells = cube(-8);
    std::printf("block_size=16 cells=%zu warmup=%d samples=%d\n", cells.size(), benchmark::warmup, benchmark::samples);
    // 对 [-8,7] 范围直接用符号生成参考值，不依赖被测拆分和还原函数。
    std::vector<ChunkAddress> addresses(cells.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        for (int axis = 0; axis < 3; ++axis) {
            const auto value = cells[i][axis];
            addresses[i].chunk[axis] = value < 0 ? -1 : 0;
            addresses[i].local[axis] = value < 0 ? value + size : value;
        }
    }
    std::vector<std::optional<ChunkAddress>> split(cells.size());
    std::vector<std::optional<Coord>> joined(cells.size());
    if (!report("split_cell", cells.size(), [&] {
            for (std::size_t i = 0; i < cells.size(); ++i)
                split[i] = split_cell(cells[i], size);
            return split.data();
        }, [&](const auto* result) {
            for (std::size_t i = 0; i < cells.size(); ++i)
                if (!result[i] || result[i]->chunk != addresses[i].chunk ||
                    result[i]->local != addresses[i].local) return false;
            return true;
        })) return 1;
    if (!report("join_cell", cells.size(), [&] {
            for (std::size_t i = 0; i < cells.size(); ++i)
                joined[i] = join_cell(addresses[i], size);
            return joined.data();
        }, [&](const auto* result) {
            for (std::size_t i = 0; i < cells.size(); ++i)
                if (!result[i] || *result[i] != cells[i]) return false;
            return true;
        })) return 2;

    // 跨原点的立方体中，所有触及的块边界均在八块内部。
    const std::vector<Coord> eight{{-1,-1,-1}, {-1,-1,0}, {-1,0,-1}, {-1,0,0},
                                   {0,-1,-1}, {0,-1,0}, {0,0,-1}, {0,0,0}};
    if (!report("affected_chunks_centered", 1, [&] { return affected_chunks(cells, size); },
        [&](const auto& result) {
            return result && result->changed == eight && result->refresh == eight;
        })) return 3;

    // 同样 4096 个变化单元平移到整块，六个相邻块只刷新，不计入内容变化。
    const auto aligned = cube(0);
    const std::vector<Coord> origin{{0,0,0}};
    const std::vector<Coord> seven{{-1,0,0}, {0,-1,0}, {0,0,-1}, {0,0,0},
                                  {0,0,1}, {0,1,0}, {1,0,0}};
    if (!report("affected_chunks_aligned", 1, [&] { return affected_chunks(aligned, size); },
        [&](const auto& result) {
            return result && result->changed == origin && result->refresh == seven;
        })) return 4;
}
