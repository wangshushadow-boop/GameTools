#include <gametools/voxel/components.hpp>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

using namespace gametools::voxel;

int main() {
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto last = std::numeric_limits<MaterialId>::max();
    constexpr Coord shapes[]{{3, 2, 2}, {2, 3, 2}, {2, 2, 3}, {4, 2, 2}, {5, 3, 1}};
    unsigned cases = 0, calls = 0;
    for (const auto& extent : shapes) {
        // 沿用 X 最快布局。逐对比较局部曼哈顿距离，不调用任何分块或索引函数。
        std::vector<Coord> points;
        for (std::int64_t z = 0; z < extent[2]; ++z)
            for (std::int64_t y = 0; y < extent[1]; ++y)
                for (std::int64_t x = 0; x < extent[0]; ++x)
                    points.push_back({x, y, z});
        const auto n = points.size();
        std::array<unsigned, 16> adjacency{};
        if (n > adjacency.size()) return 2;
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                std::int64_t distance = 0;
                for (int axis = 0; axis < 3; ++axis)
                    distance += std::abs(points[i][axis] - points[j][axis]);
                if (distance <= 1) adjacency[i] |= 1u << j;
            }
        }
        Coord top{};
        for (int axis = 0; axis < 3; ++axis) top[axis] = high - (extent[axis] - 1);
        const Coord origins[]{{0, 0, 0}, {-1, -1, -1}, {low, low, low}, top};
        for (unsigned mask = 0; mask < (1u << n); ++mask) {
            ++cases;
            // 只在实心单元之间计算 Warshall 传递闭包，包含自反关系。
            std::array<unsigned, 16> reach{};
            std::vector<MaterialId> materials(n);
            for (std::size_t i = 0; i < n; ++i) {
                if (!(mask & (1u << i))) continue;
                reach[i] = adjacency[i] & mask;
                materials[i] = i == 0 ? last : static_cast<MaterialId>(i);
            }
            for (std::size_t k = 0; k < n; ++k)
                for (std::size_t i = 0; i < n; ++i)
                    if (reach[i] & (1u << k)) reach[i] |= reach[k];

            // 闭包每一行的最低有效位即该片最小线性下标。
            std::vector<std::size_t> labels(n), sizes;
            for (std::size_t i = 0; i < n; ++i) {
                if (!reach[i]) continue;
                const auto first = static_cast<std::size_t>(std::countr_zero(reach[i]));
                if (i == first) {
                    sizes.push_back(static_cast<std::size_t>(std::popcount(reach[i])));
                    labels[i] = sizes.size();
                } else {
                    labels[i] = labels[first];
                }
            }
            const auto before = materials;
            for (const auto& origin : origins) {
                const auto result = label_components({origin, extent}, materials, RegionCoverage::Complete);
                ++calls;
                if (result.status != ComponentStatus::Success || result.labels != labels ||
                    result.sizes != sizes || materials != before) {
                    std::cerr << "V3 mismatch extent=" << extent[0] << 'x' << extent[1] << 'x' << extent[2]
                              << " origin=" << origin[0] << ',' << origin[1] << ',' << origin[2]
                              << " mask=" << mask << " status=" << int(result.status)
                              << " labels_ok=" << (result.labels == labels)
                              << " sizes_ok=" << (result.sizes == sizes)
                              << " input_ok=" << (materials == before) << '\n';
                    return 1;
                }
            }
        }
    }
    std::cout << "V3 oracle: " << cases << " occupancy cases, " << calls << " calls passed\n";
}
