#include <gametools/voxel/components.hpp>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::voxel;
    using S = ComponentStatus;
    using Materials = std::vector<MaterialId>;
    using Labels = std::vector<std::size_t>;
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto max_material = std::numeric_limits<MaterialId>::max();
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "components_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const auto expect = [&](Region region, const Materials& data, const ComponentResult& expected,
                            int line, RegionCoverage coverage = RegionCoverage::Complete) {
        const auto before = data;
        const auto result = label_components(region, data, coverage);
        check(result == expected && data == before, line);
    };

    // 跨块墙及其平移副本。开口仍可经顶排绕行，清除整列后左右各剩六格。
    for (const auto x : {0, 16}) {
        const Region wall{{x - 2, 0, 0}, {5, 3, 1}};
        Materials bricks(15, 7);
        const ComponentResult full{S::Success, Labels(15, 1), {15}};
        expect(wall, bricks, full, __LINE__);
        const CellEdit opening[]{{{x, 0, 0}, 0}, {{x, 1, 0}, 0}};
        check(apply_edits(wall, bricks, opening, 16).status == EditStatus::Success, __LINE__);
        expect(wall, bricks, {S::Success, {1,1,0,1,1, 1,1,0,1,1, 1,1,1,1,1}, {13}}, __LINE__);

        const CellEdit repair[]{{{x, 0, 0}, 5}, {{x, 1, 0}, max_material}};
        check(apply_edits(wall, bricks, repair, 16).changes.size() == 2, __LINE__);
        expect(wall, bricks, full, __LINE__);
        const CellEdit column[]{{{x, 0, 0}, 0}, {{x, 1, 0}, 0}, {{x, 2, 0}, 0}};
        check(apply_edits(wall, bricks, column, 16).changes.size() == 3, __LINE__);
        expect(wall, bricks, {S::Success, {1,1,0,2,2, 1,1,0,2,2, 1,1,0,2,2}, {6, 6}}, __LINE__);
        const CellEdit rebuild[]{{{x, 0, 0}, 7}, {{x, 1, 0}, 7}, {{x, 2, 0}, 7}};
        check(apply_edits(wall, bricks, rebuild, 16).changes.size() == 3, __LINE__);
        expect(wall, bricks, full, __LINE__);
        const CellEdit remove_corner[]{{{x - 2, 0, 0}, 0}};
        check(apply_edits(wall, bricks, remove_corner, 16).changes.size() == 1, __LINE__);
        expect(wall, bricks, {S::Success, {0,1,1,1,1, 1,1,1,1,1, 1,1,1,1,1}, {14}}, __LINE__);
    }

    // 两根竖杆在另一块内还有横梁。仅检查本次编辑的刷新范围会误判为断开。
    const Region frame{{4, 1, 5}, {3, 17, 1}};
    Materials bars(51, 1);
    for (int row = 1; row < 16; ++row) bars[3 * row + 1] = 0;
    const CellEdit cut[]{{{5, 1, 5}, 0}};
    const auto edit = apply_edits(frame, bars, cut, 16);
    check(edit.status == EditStatus::Success && edit.chunks.refresh == std::vector<Coord>{{0, 0, 0}}, __LINE__);
    expect(frame, bars, {S::Success, Labels(bars.begin(), bars.end()), {35}}, __LINE__);

    // 棱接触、角接触都不连接。相邻下标不能绕过行尾或层尾，标签按线性下标分配。
    const Region cube{{-1, -1, -1}, {2, 2, 2}};
    expect(cube, {0,1,1,0, 1,0,0,1}, {S::Success, {0,1,2,0, 3,0,0,4}, {1,1,1,1}}, __LINE__);
    expect(cube, {1,0,0,0, 0,0,0,1}, {S::Success, {1,0,0,0, 0,0,0,2}, {1,1}}, __LINE__);
    expect(cube, Materials(8, 0), {S::Success, Labels(8, 0), {}}, __LINE__);
    // 格数与标签一一对应，不能按片大小重新排序。
    expect({{}, {8, 1, 1}}, {9, 8, 0, 7, 0, 6, 5, 4},
           {S::Success, {1, 1, 0, 2, 0, 3, 3, 3}, {2, 1, 3}}, __LINE__);

    // 非立方区域，必须沿 +Z、+Y、+X、−Y、−Z 路径才能连到首行末端。
    expect({{-1, -1, -1}, {3, 2, 2}}, {1,0,2, 0,0,0, 3,0,4, 5,6,7},
           {S::Success, {1,0,1, 0,0,0, 1,0,1, 1,1,1}, {7}}, __LINE__);
    expect({{low, high, high}, {1, 1, 1}}, {max_material}, {S::Success, {1}, {1}}, __LINE__);
    expect({{high - 1, low, 0}, {2, 1, 1}}, {1, 2}, {S::Success, {1, 1}, {2}}, __LINE__);
    expect({{}, {1, 1, 65536}}, Materials(65536, 7), {S::Success, Labels(65536, 1), {65536}}, __LINE__);

    // 即使数组长度正确，也不能把未加载单元的占位值当成真正的空气。
    const Region line{{0, 0, 0}, {3, 1, 1}};
    expect(line, {1, 0, 1}, {S::IncompleteData}, __LINE__, RegionCoverage::Incomplete);
    expect(line, {1, 0, 1}, {S::Success, {1, 0, 2}, {1, 1}}, __LINE__);
    expect(line, {}, {S::IncompleteData}, __LINE__);
    expect(line, {1, 1}, {S::IncompleteData}, __LINE__);
    expect(line, {1, 1, 1, 1}, {S::InvalidInput}, __LINE__);
    expect({{}, {0, 1, 1}}, {}, {S::InvalidInput}, __LINE__);
    expect({{}, {1, low, 1}}, {}, {S::InvalidInput}, __LINE__);
    expect({{}, {high, high, 2}}, {1, 1}, {S::InvalidInput}, __LINE__);
    expect({{0, 0, high}, {1, 1, 2}}, {1, 1}, {S::CoordinateOverflow}, __LINE__);
    return failures ? 1 : 0;
}
