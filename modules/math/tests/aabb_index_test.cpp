#include <gametools/math/aabb_index.hpp>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

using namespace gametools::math;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "aabb_index_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const Aabb box{{-2, -1, 0}, {2, 3, 4}};
    const Aabb point{box.max, box.max};
    std::vector<std::int32_t> hits{42};
    const AabbIndex empty(std::vector<Aabb>{});
    empty.find(box, hits);
    check(!empty.region() && hits.empty(), __LINE__);

    // 无效项不扩大范围，也不能让后续编号前移。接触面、棱、顶点均算相交。
    const Aabb reversed{{5, 0, 0}, {4, 1, 1}};
    const Aabb nan{{0, std::numeric_limits<double>::quiet_NaN(), 0}, {1, 1, 1}};
    const Aabb inf{{0, 0, 0}, {1, 1, std::numeric_limits<double>::infinity()}};
    check(!AabbIndex({reversed, nan, inf}).region(), __LINE__);
    const AabbIndex index({reversed, box, nan, point, inf, point});
    const auto bounds = index.region();
    check(bounds && bounds->min == box.min && bounds->max == box.max, __LINE__);
    index.find({{2, 1, 1}, {3, 2, 2}}, hits);
    check(hits == std::vector<std::int32_t>{1}, __LINE__);
    index.find({{2, 3, 1}, {3, 4, 2}}, hits);
    check(hits == std::vector<std::int32_t>{1}, __LINE__);
    for (const auto& invalid : {reversed, nan, inf}) {
        index.find(point, hits, 5);
        check(hits == std::vector<std::int32_t>{1, 3}, __LINE__);
        index.find(invalid, hits);
        check(hits.empty(), __LINE__);
    }
    index.find(point, hits);
    check(hits == std::vector<std::int32_t>{1, 3, 5}, __LINE__);

    const Aabb gap{{2.25, 3.25, 4.25}, {3, 4, 5}};
    index.find(gap, hits);
    check(hits.empty(), __LINE__);
    index.find(gap.expanded(.25), hits);
    check(hits == std::vector<std::int32_t>{1, 3, 5}, __LINE__);

    // 九个同心盒跨叶，直接相加再取中点会溢出。总范围还要包含远处的独立盒。
    constexpr double large = std::numeric_limits<double>::max();
    const Aabb far_box{{large / 2, -1, -4}, {large, 1, 0}};
    std::vector<Aabb> cluster(9, far_box);
    cluster.push_back(box);
    const AabbIndex split(cluster);
    const auto region = split.region();
    const Aabb total{{-2, -1, -4}, {large, 3, 4}};
    check(region && region->min == total.min && region->max == total.max, __LINE__);
    split.find(far_box, hits);
    check(hits == std::vector<std::int32_t>{0, 1, 2, 3, 4, 5, 6, 7, 8}, __LINE__);

    // 乱序输入跨越多个叶子，逐盒扫描独立核对命中顺序和排他上界。
    constexpr int count = 65;
    std::vector<Aabb> boxes;
    for (int i = 0; i < count; ++i) {
        const double x = i * 13 % 17 - 8, y = i * 5 % 11 - 5, z = i % 7 - 3;
        boxes.push_back({{x, y, z}, {x + 4, y + 3, z + 2}});
    }
    const AabbIndex tree(boxes);
    const auto bytes = tree.reserved_bytes();
    for (const auto& q : boxes) {
        for (int before : {-1, 0, 1, 17, 64, 99}) {
            std::vector<std::int32_t> expected;
            for (int i = 0; i < before && i < count; ++i) {
                const auto& b = boxes[i];
                if (b.min[0] <= q.max[0] && b.max[0] >= q.min[0] &&
                    b.min[1] <= q.max[1] && b.max[1] >= q.min[1] &&
                    b.min[2] <= q.max[2] && b.max[2] >= q.min[2]) expected.push_back(i);
            }
            tree.find(q, hits, before);
            check(hits == expected, __LINE__);
        }
    }
    check(tree.reserved_bytes() == bytes, __LINE__);
    for (int i = 0; i < count; ++i)
        check(tree[i].min == boxes[i].min && tree[i].max == boxes[i].max, __LINE__);
    return failures != 0;
}
