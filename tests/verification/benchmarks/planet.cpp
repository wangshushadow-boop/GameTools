#include "benchmark.hpp"
#include <gametools/planet/grid.hpp>
#include <gametools/terrain/field.hpp>
#include <cstdio>

using namespace gametools;

namespace {

bool report(const char* name, std::size_t count, auto run, auto expected) {
    benchmark::Measurement m{};
    if (benchmark::measure(m, run, [=](auto result) { return result == expected; })) return false;
    std::printf("workload=%s points=%zu median_us=%.3f p95_us=%.3f ns_per_point=%.3f new_per_sample=%zu\n",
                name, count, m.median_us, m.p95_us, 1000. * m.median_us / count, m.allocations);
    return true;
}

// 均匀抽取面，用三个角点之和指向面心。建网和准备输入不计时。
bool locate(unsigned level, const char* name) {
    const auto grid = planet::SphereGrid::build(level);
    if (!grid) return false;
    std::array<planet::Point, 512> points{};
    std::size_t expected = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto index = i * grid->triangles().size() / points.size();
        expected += index;
        for (auto vertex : grid->triangles()[index])
            for (int k = 0; k < 3; ++k)
                points[i][k] += grid->directions()[vertex][k];
    }
    return report(name, points.size(), [&] {
        std::size_t sum = 0;
        for (const auto& point : points) {
            const auto hit = grid->locate(point);
            if (!hit) return std::size_t{0};
            sum += hit->triangle;
        }
        return sum;
    }, expected);
}

// 24 米区块的 25 个格点向两侧各加一层差分邻点。胶囊整体在球内。
int carve() {
    constexpr terrain::Point tunnel[] = {{96, 0, -8}, {96, 0, 8}};
    int removed = 0;
    for (int z = -13; z <= 13; ++z)
    for (int y = -13; y <= 13; ++y)
    for (int x = -13; x <= 13; ++x) {
        const terrain::Point p{96. + x, double(y), double(z)};
        const auto rock = terrain::shell_density(p, 100, 0);
        const auto hit = terrain::closest_on_path(p, tunnel);
        if (!rock || !hit) return -1;
        const auto after = terrain::apply_brush(*rock, hit->distance, {2.5, 1.75}, terrain::Brush::Dig);
        if (!after) return -1;
        removed += *rock < 0 && *after > 0;
    }
    return removed;
}

} // namespace

int main() {
    std::printf("warmup=%d samples=%d\n", benchmark::warmup, benchmark::samples);
    if (!locate(4, "locate_4") || !locate(6, "locate_6")) return 1;
    // 轴向 17 层各有 21 个格点，两端各加 21、9 个格点。
    return report("carve_chunk", 27 * 27 * 27, carve, 17 * 21 + 2 * (21 + 9)) ? 0 : 1;
}
