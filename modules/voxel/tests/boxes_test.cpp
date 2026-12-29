#include <gametools/voxel/boxes.hpp>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <source_location>
#include <vector>

namespace {
void check(bool ok, std::source_location at = std::source_location::current()) {
    if (!ok) {
        std::cerr << "检查失败 " << at.file_name() << ':' << at.line() << '\n';
        std::exit(EXIT_FAILURE);
    }
}
} // namespace

int main() {
    using namespace gametools::voxel;
    const Region region{{-1, -3, -5}, {2, 2, 2}};
    std::size_t clears = 0;
    // 空格和两种材料。每轴可选前格、后格或两格，逐格判定清除范围。
    for (int pattern = 0; pattern < 6561; ++pattern) {
        std::vector<MaterialId> cells(8);
        int digits = pattern;
        for (auto& cell : cells) {
            cell = digits % 3;
            digits /= 3;
        }
        const auto boxes = merge_material_boxes(region, cells);
        check(boxes && rasterize_boxes(region, *boxes, 8) == cells);
        if (pattern == 0) check(boxes->empty());
        if (pattern == 6560) check(*boxes == std::vector<MaterialBox>{{region, 2}});
        for (int selector = 0; selector < 27; ++selector) {
            Region cut = region;
            int axes = selector;
            for (int axis = 0; axis < 3; ++axis) {
                const int part = axes % 3;
                axes /= 3;
                if (part != 2) cut.extent[axis] = 1;
                if (part == 1) ++cut.origin[axis];
            }
            auto actual = cells, expected = cells;
            std::size_t count = 0;
            for (int i = 0; i < 8; ++i) {
                bool inside = true;
                for (int axis = 0; axis < 3; ++axis) {
                    const auto p = region.origin[axis] + ((i >> axis) & 1);
                    inside &= p >= cut.origin[axis] && p < cut.origin[axis] + cut.extent[axis];
                }
                if (inside && expected[i]) {
                    expected[i] = 0;
                    ++count;
                }
            }
            check(clear_box(region, actual, cut) == count && actual == expected);
            check(clear_box(region, actual, cut) == 0 && actual == expected);
            ++clears;
        }
    }

    const std::vector<MaterialId> corner{1, 1, 1, 0, 1, 1, 1, 0};
    check(merge_material_boxes(region, corner) == std::vector<MaterialBox>{
        {{{-1, -3, -5}, {2, 1, 2}}, 1}, {{{-1, -2, -5}, {1, 1, 2}}, 1}});
    constexpr auto lo = std::numeric_limits<std::int64_t>::min();
    constexpr auto hi = std::numeric_limits<std::int64_t>::max();
    const Region limit{{lo, -1, hi}, {2, 2, 1}};
    const std::vector<MaterialId> full{1, 1, 1, 1};
    const std::vector<MaterialBox> solid{{limit, 1}};
    check(merge_material_boxes(limit, full) == solid);
    check(rasterize_boxes(limit, solid, 4) == full);
    check(!rasterize_boxes(limit, solid, 3));
    check(!rasterize_boxes(limit, std::vector<MaterialBox>{{limit, 1}, {limit, 1}}, 4));
    check(!rasterize_boxes(limit, std::vector<MaterialBox>{{limit, 0}}, 4));
    check(!merge_material_boxes(region, full));
    auto actual = full;
    for (Region bad : {Region{{lo, -1, hi}, {2, 2, 2}}, Region{{lo, -1, hi}, {2, 3, 1}},
                       Region{{lo, -1, hi}, {2, 0, 1}}, Region{{lo, -2, hi}, {2, 2, 1}}}) {
        check(!clear_box(limit, actual, bad) && actual == full);
        check(!rasterize_boxes(limit, std::vector<MaterialBox>{{bad, 1}}, 4));
    }
    check(!clear_box(region, actual, region) && actual == full);
    const Region overflow{{lo, -1, hi}, {2, 1, 2}};
    check(!clear_box(overflow, actual, limit) && actual == full);
    check(!merge_material_boxes(overflow, full) && !rasterize_boxes(overflow, {}, 4));
    check(clear_box(limit, actual, limit) == 4 && actual == std::vector<MaterialId>(4));

    // 跨字切口、重复刀盒、末字填充及整笔拒绝。重新合并后应能还原每个占用位。
    const Region strip{{-32, 0, 0}, {67, 1, 1}}, gap{{31, 0, 0}, {2, 1, 1}};
    auto packed = pack_solid(strip, {&strip, 1}, 67);
    check(packed && packed->words == std::vector<std::uint64_t>{~std::uint64_t{}, 7});
    check(!pack_solid(strip, {&strip, 1}, 66));
    const Region duplicate[]{gap, gap};
    check(!pack_solid(strip, duplicate, 67));
    const auto saved = *packed;
    const Region rejected[]{gap, {{34, 0, 0}, {2, 1, 1}}};
    check(!erase_solid(*packed, rejected, 67) && *packed == saved);
    check(erase_solid(*packed, duplicate, 67) == 2 && erase_solid(*packed, duplicate, 67) == 0);
    const auto restored = unpack_solid(*packed, 67);
    check(restored && restored->size() == 2 && pack_solid(strip, *restored, 67) == packed);
    packed->words.back() |= 8;
    check(!unpack_solid(*packed, 67));
    check(!prefer_voxels(2, 8, 16) && prefer_voxels(3, 8, 16));
    check(prefer_voxels(std::numeric_limits<std::size_t>::max(), 2, 1024));
    std::cout << "V6 patterns=6561 clears=" << clears << " repeated=" << clears << " boundaries=ok\n";
}
