#include <gametools/voxel/chunk.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::voxel;
    using Int = std::int64_t;
    constexpr auto low = std::numeric_limits<Int>::min();
    constexpr auto high = std::numeric_limits<Int>::max();
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "chunk_test.cpp:%d\n", line);
            ++failures;
        }
    };

    // 块长 16，验证负半轴、原点和正半轴的边界归属。
    for (auto [x, chunk, local] : std::array<Coord, 6>{{
             {-17, -2, 15}, {-16, -1, 0}, {-1, -1, 15},
             {0, 0, 0}, {15, 0, 15}, {16, 1, 0}}}) {
        const Coord cell{x, -17, 16};
        const ChunkAddress address{{chunk, -2, 1}, {local, 15, 0}};
        check(split_cell(cell, 16) == address, __LINE__);
        check(join_cell(address, 16) == cell, __LINE__);
    }

    // 即使块起点小于最小坐标，加上块内偏移后的合法单元仍可还原。
    for (Int size : std::array<Int, 6>{1, 2, 3, 16, 257, high}) {
        for (Int x : std::array<Int, 9>{low, low + 1, -size, -1, 0, 1, size, high - 1, high}) {
            const Coord cell{x, low, high};
            const auto address = split_cell(cell, size);
            check(address && join_cell(*address, size) == cell, __LINE__);
        }
    }
    check(!join_cell({{low / 3 - 1, 0, 0}, {0, 0, 0}}, 3), __LINE__);
    check(join_cell({{low / 3 - 1, 0, 0}, {1, 0, 0}}, 3) == Coord{low, 0, 0}, __LINE__);
    check(!join_cell({{0, high / 3, 0}, {0, 2, 0}}, 3), __LINE__);
    check(!join_cell({{0, 0, high}, {}}, 2), __LINE__);
    check(!join_cell({{low, 0, 0}, {}}, 2), __LINE__);
    check(!join_cell({{}, {0, -1, 0}}, 16), __LINE__);
    check(!join_cell({{}, {0, 0, 16}}, 16), __LINE__);
    for (Int size : std::array<Int, 3>{0, -1, low}) {
        check(!split_cell({}, size) && !join_cell({}, size), __LINE__);
        check(!local_index({}, size) && !local_coord(0, size), __LINE__);
        check(!chunk_samples({}, size, 0) && !chunks_for_sample({}, size, 0), __LINE__);
        check(!affected_chunks({}, size), __LINE__);
    }

    // 块内采用 X 最快、Z 最慢的线性布局，不要求块长为二次幂。
    check(local_index({2, 1, 3}, 5) == 82, __LINE__);
    for (Int i = 0; i < 125; ++i) {
        const auto local = local_coord(i, 5);
        check(local && local_index(*local, 5) == i, __LINE__);
    }
    check(local_coord(0, 1) == Coord{} && !local_coord(1, 1), __LINE__);
    check(!local_coord(-1, 5) && !local_coord(125, 5), __LINE__);
    check(!local_index({-1, 0, 0}, 5) && !local_index({0, 5, 0}, 5), __LINE__);
    check(local_index({0, 1, 0}, high) == high, __LINE__);
    check(local_coord(high, high) == Coord{0, 1, 0}, __LINE__);
    check(!local_index({1, 1, 0}, high) && !local_index({0, 0, 1}, high), __LINE__);

    // 24 格区块含法线差分邻点，每轴 27 个格点。八块共享同一角点。
    check(chunk_samples({-1, 0, 1}, 24, 1) == CoordRange{{-25, -1, 23}, {1, 25, 49}}, __LINE__);
    check(chunks_for_sample({-24, 0, 0}, 24, 1) == CoordRange{{-2, -1, -1}, {-1, 0, 0}}, __LINE__);
    check(chunks_for_sample({-1, 1, 2}, 24, 1) == CoordRange{{-1, -1, 0}, {0, 0, 0}}, __LINE__);

    // 独立枚举小范围的块和格点，直接按采样区间判断正反查询，覆盖外层宽于一整块。
    for (Int size : {1, 3, 24}) {
        for (Int halo : std::array<Int, 3>{0, 1, size + 1}) {
            for (Int k = -6; k <= 6; ++k) {
                const Int first = k * size - halo, last = (k + 1) * size + halo;
                const auto samples = chunk_samples({k, 0, 0}, size, halo);
                check(samples && samples->min[0] == first && samples->max[0] == last, __LINE__);
                for (Int p = -2 * size; p <= 2 * size; ++p) {
                    const auto blocks = chunks_for_sample({p, 0, 0}, size, halo);
                    check(blocks && (blocks->min[0] <= k && k <= blocks->max[0]) ==
                                    (first <= p && p <= last), __LINE__);
                }
            }
        }
    }
    check(!chunk_samples({}, 24, -1) && !chunks_for_sample({}, 24, -1), __LINE__);
    check(chunk_samples({-1, -1, -1}, high, 1) == CoordRange{{low, low, low}, {1, 1, 1}}, __LINE__);
    check(!chunk_samples({0, low, 0}, 1, 1) && !chunk_samples({0, 0, high}, 1, 0), __LINE__);
    check(!chunk_samples({high, 0, 0}, 2, 0), __LINE__);
    check(chunks_for_sample({}, 1, high) == CoordRange{{low, low, low}, {high, high, high}}, __LINE__);
    check(!chunks_for_sample({low, 0, 0}, 1, 0) && !chunks_for_sample({0, high, 0}, 1, 1), __LINE__);

    // 精确比较两个集合，同时验证不改输入、重复处理和调换顺序的结果。
    const auto updates = [&](std::vector<Coord> cells, Int size, const ChunkUpdates& expected, int line) {
        const auto before = cells;
        check(affected_chunks(cells, size) == expected && cells == before, line);
        std::ranges::reverse(cells);
        check(affected_chunks(cells, size) == expected, line);
    };
    updates({}, 16, {}, __LINE__);
    updates({{2, 5, 5}}, 16, {{{0, 0, 0}}, {{0, 0, 0}}}, __LINE__);
    updates({{-1, 5, 5}}, 16, {{{-1, 0, 0}}, {{-1, 0, 0}, {0, 0, 0}}}, __LINE__);
    updates({{0, 5, 5}, {-1, 5, 5}, {0, 5, 5}, {-2, 5, 5}}, 16,
            {{{-1, 0, 0}, {0, 0, 0}}, {{-1, 0, 0}, {0, 0, 0}}}, __LINE__);
    updates({{-16, 15, 0}}, 16,
            {{{-1, 0, 0}}, {{-2, 0, 0}, {-1, 0, -1}, {-1, 0, 0}, {-1, 1, 0}}}, __LINE__);
    // 块长为 1 时，一个格子同时触及三个轴的正负两面。
    updates({{0, 0, 0}}, 1, {{{0, 0, 0}}, {{-1, 0, 0}, {0, -1, 0}, {0, 0, -1},
                                          {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}}}, __LINE__);
    for (const Coord edge : {Coord{low, 0, 0}, Coord{0, high, 0}, Coord{0, 0, low}}) {
        std::array<Coord, 2> batch{Coord{}, edge};
        const auto before = batch;
        check(!affected_chunks(batch, 1) && !affected_chunks(batch, 2) && batch == before, __LINE__);
    }
    return failures ? 1 : 0;
}
