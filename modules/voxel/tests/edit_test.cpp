#include <gametools/voxel/edit.hpp>
#include <gametools/voxel/cell_damage.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::voxel;
    using S = EditStatus;
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto last_material = std::numeric_limits<MaterialId>::max();
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "edit_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const auto reject = [&](Region region, std::vector<MaterialId> data, std::vector<CellEdit> edits,
                            std::int64_t size, S status, int line) {
        const auto before = data;
        const auto requests = edits;
        const EditResult expected{status, {}, {}};
        check(plan_edits(region, data, edits, size) == expected && data == before && edits == requests, line);
        check(apply_edits(region, data, edits, size) == expected && data == before && edits == requests, line);
        std::ranges::reverse(edits);
        check(apply_edits(region, data, edits, size) == expected && data == before, line);
    };

    // 跨原点填充、清除、换料。远端的同值写入不应引入额外刷新块。
    const Region strip{{-2, 5, 5}, {19, 1, 1}};
    std::array<MaterialId, 19> data{3, 4};
    data.back() = 9;
    const auto original = data;
    std::vector<CellEdit> writes{{{0, 5, 5}, 6}, {{-1, 5, 5}, 0}, {{16, 5, 5}, 9},
                                 {{-2, 5, 5}, last_material}, {{0, 5, 5}, 6}};
    const auto requests = writes;
    const EditResult expected{
        S::Success, {{{-2, 5, 5}, 3, last_material}, {{-1, 5, 5}, 4, 0}, {{0, 5, 5}, 0, 6}},
        {{{-1, 0, 0}, {0, 0, 0}}, {{-1, 0, 0}, {0, 0, 0}}}};
    const EditResult unchanged{S::Success, {}, {}};
    check(apply_edits(strip, data, {}, 16) == unchanged && data == original, __LINE__);
    check(plan_edits(strip, data, writes, 16) == expected && data == original && writes == requests, __LINE__);
    std::ranges::reverse(writes);
    const auto reversed = writes;
    auto after = original;
    after[0] = last_material;
    after[1] = 0;
    after[2] = 6;
    check(apply_edits(strip, data, writes, 16) == expected && writes == reversed && data == after, __LINE__);
    check(apply_edits(strip, data, writes, 16) == unchanged && data == after, __LINE__);

    // 计划中的 5×3 墙。先开两格门洞，按差量补回，再清除整列。
    const Region wall{{-2, 0, 0}, {5, 3, 1}};
    std::array<MaterialId, 15> bricks;
    bricks.fill(7);
    const auto full = bricks;
    const CellEdit opening[]{{{0, 0, 0}, 0}, {{0, 1, 0}, 0}, {{0, 0, 0}, 0}};
    const auto cut = apply_edits(wall, bricks, opening, 16);
    const ChunkUpdates boundary{{{0, 0, 0}}, {{-1, 0, 0}, {0, -1, 0}, {0, 0, -1}, {0, 0, 0}}};
    check(cut == EditResult{S::Success, {{{0, 0, 0}, 7, 0}, {{0, 1, 0}, 7, 0}}, boundary}, __LINE__);
    check(bricks[2] == 0 && bricks[7] == 0 && std::ranges::count(bricks, 7) == 13, __LINE__);
    std::vector<CellEdit> repair;
    for (const auto& change : cut.changes) repair.push_back({change.cell, change.before});
    check(apply_edits(wall, bricks, repair, 16).chunks == boundary && bricks == full, __LINE__);
    check(apply_edits(wall, bricks, repair, 16) == unchanged && bricks == full, __LINE__);
    const CellEdit column[]{{{0, 0, 0}, 0}, {{0, 1, 0}, 0}, {{0, 2, 0}, 0}};
    check(apply_edits(wall, bricks, column, 16).changes.size() == 3 &&
          bricks[12] == 0 && std::ranges::count(bricks, 7) == 12, __LINE__);

    // 非立方区域的 X、Y、Z 步长分别为 1、2、6。差量按坐标排序，与存储顺序无关。
    const Region box{{-1, -1, -1}, {2, 3, 2}};
    std::array<MaterialId, 12> volume{};
    const CellEdit fill[]{{{0, 1, 0}, 2}, {{0, -1, -1}, 4}, {{-1, 0, 0}, 3}};
    const auto filled = apply_edits(box, volume, fill, 1);
    const std::vector<CellChange> sorted{{{-1, 0, 0}, 0, 3}, {{0, -1, -1}, 0, 4}, {{0, 1, 0}, 0, 2}};
    check(filled.status == S::Success && filled.changes == sorted, __LINE__);
    check(volume[11] == 2 && volume[8] == 3 && volume[1] == 4 && std::ranges::count(volume, 0) == 9, __LINE__);
    // 用命中查询读回这三格，伤痕所在的下标 8 也应指向编辑写入的材料。
    const MaterialDurability rules[]{{2, 20}, {3, 30}, {4, 40}};
    const CellScar scars[]{{{-1, 0, 0}, 3, 15}};
    const Coord hits[]{{0, 1, 0}, {-1, 0, 0}, {0, -1, -1}};
    const auto before_hits = volume;
    const auto targets = collect_cell_targets({box, volume, rules, scars, RegionCoverage::Complete}, hits);
    check(targets == CellTargets{CellDamageStatus::Success, {{{-1, 0, 0}, 3, 15, 30},
          {{0, -1, -1}, 4, 40, 40}, {{0, 1, 0}, 2, 20, 20}}} && volume == before_hits, __LINE__);

    // 同格冲突要先于同值过滤。前面的合法写入不能部分生效。
    const Region pair{{0, 0, 0}, {2, 1, 1}};
    const CellEdit valid{{0, 0, 0}, 2};
    reject(pair, {1, 3}, {valid, {{1, 0, 0}, 3}, {{1, 0, 0}, 0}}, 16, S::ConflictingWrites, __LINE__);
    reject(pair, {1, 3}, {valid, {{1, 0, 0}, 5}, {{1, 0, 0}, 6}}, 16, S::ConflictingWrites, __LINE__);
    for (const Coord cell : {Coord{-1, 0, 0}, Coord{2, 0, 0}, Coord{0, -1, 0}, Coord{0, 1, 0},
                             Coord{0, 0, -1}, Coord{0, 0, 1}, Coord{low, 0, 0}, Coord{high, 0, 0}}) {
        reject(pair, {1, 3}, {valid, {cell, 0}}, 16, S::OutOfBounds, __LINE__);
    }
    reject(pair, {1, 3}, {valid, {{0, 0, 0}, 3}, {{2, 0, 0}, 0}}, 16, S::OutOfBounds, __LINE__);
    reject(pair, {1}, {valid}, 16, S::InvalidInput, __LINE__);
    reject(pair, {1, 2, 3}, {}, 16, S::InvalidInput, __LINE__);
    reject(pair, {1, 3}, {}, 0, S::InvalidInput, __LINE__);
    reject(pair, {1, 3}, {valid}, -1, S::InvalidInput, __LINE__);
    reject({{}, {1, 0, 1}}, {}, {}, 16, S::InvalidInput, __LINE__);
    reject({{}, {1, 1, low}}, {}, {}, 16, S::InvalidInput, __LINE__);
    reject({{}, {high, high, 2}}, {1, 3}, {}, 16, S::InvalidInput, __LINE__);
    reject({{high, 0, 0}, {2, 1, 1}}, {1, 3}, {}, 16, S::CoordinateOverflow, __LINE__);

    // 变化单元需要越界的面邻格，必须放弃整批。同值写入则无需刷新这个边界。
    const Region edge{{high - 1, 5, 5}, {2, 1, 1}};
    reject(edge, {1, 3}, {{{high - 1, 5, 5}, 2}, {{high, 5, 5}, 0}}, 16, S::CoordinateOverflow, __LINE__);
    reject({{low, 0, 0}, {1, 1, 1}}, {1}, {{{low, 0, 0}, 2}}, 1, S::CoordinateOverflow, __LINE__);
    std::array<MaterialId, 2> extreme{1, 3};
    const CellEdit same[]{{{high, 5, 5}, 3}};
    check(apply_edits(edge, extreme, same, 16) == unchanged, __LINE__);
    const CellEdit mixed[]{{{high, 5, 5}, 3}, {{high - 1, 5, 5}, 2}};
    const Coord block{high / 16, 0, 0};
    const EditResult safe{S::Success, {{{high - 1, 5, 5}, 1, 2}}, {{block}, {block}}};
    check(apply_edits(edge, extreme, mixed, 16) == safe && extreme == std::array<MaterialId, 2>{2, 3}, __LINE__);
    return failures ? 1 : 0;
}
