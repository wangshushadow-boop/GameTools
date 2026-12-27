#include <gametools/math/polygon.hpp>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

using namespace gametools::math;
using Point = std::array<double, 3>;
using Polygon = std::vector<Point>;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "polygon_test.cpp:%d\n", line);
            ++failures;
        }
    };
    constexpr Point up{0, 0, 1};
    const Polygon box{{0, 0, 2}, {4, 0, 2}, {4, 2, 2}, {0, 2, 2}};

    // 首段是末点到首点，两侧共用交点，保留原绕序和三维坐标。
    Polygon inside = box, outside = box;
    clip_halfspace(inside, Point{0, 1, 0}, 1, 0, &outside);
    check(inside == Polygon{{0, 1, 2}, box[0], box[1], {4, 1, 2}}, __LINE__);
    check(outside == Polygon{{0, 1, 2}, {4, 1, 2}, box[2], box[3]}, __LINE__);
    clip_halfspace(inside, up, 1, 0);
    check(inside.empty(), __LINE__);
    clip_halfspace(inside, up, 2, 0, &outside);
    check(inside.empty() && outside.empty(), __LINE__);
    inside = box;
    clip_halfspace(inside, up, 2, 0, &outside);
    check(inside == box && outside == box, __LINE__);

    // 绝对公差不随原点变化。恰在容差带两端的顶点同时保留，边上不再插点。
    constexpr double x = 1.e9, e = .125;
    const Polygon strip{{x - 2*e, 0, 0}, {x - e, -1, 0}, {x + e, -1, 0},
                        {x + 2*e, 0, 0}, {x + e, 1, 0}, {x - e, 1, 0}};
    inside = strip;
    clip_halfspace(inside, Point{1, 0, 0}, x, e, &outside);
    check(inside == Polygon{strip[0], strip[1], strip[2], strip[4], strip[5]}, __LINE__);
    check(outside == Polygon{strip[1], strip[2], strip[3], strip[4], strip[5]}, __LINE__);

    // 非对称梯形的形心不同于顶点均值。绕序反转只改变面积符号。
    const Polygon trapezoid{{0, 0, 2}, {4, 0, 2}, {2, 3, 2}, {0, 3, 2}};
    const Polygon reversed(trapezoid.rbegin(), trapezoid.rend());
    Point center{};
    const auto correct_center = [&] {
        return std::abs(center[0] - 14./9.) < 1.e-12 && std::abs(center[1] - 4./3.) < 1.e-12 &&
               std::abs(center[2] - 2.) < 1.e-12;
    };
    check(signed_area(trapezoid, up, &center) == 9 && correct_center(), __LINE__);
    check(signed_area(reversed, up, &center) == -9 && correct_center(), __LINE__);
    const Polygon vertical{{1, 2, 3}, {1, 6, 3}, {1, 2, 6}};
    check(signed_area(vertical, Point{1, 0, 0}) == 6, __LINE__);
    check(signed_area(vertical, up, &center) == 0 && center == Point{}, __LINE__);
    check(signed_area(Polygon{}, up) == 0 && signed_area(Polygon{box[0], box[1]}, up) == 0, __LINE__);

    // 首边会切开原区域。后续发现无交或仅共边时，必须撤回临时碎片，保留原顶点及顺序。
    using Regions = std::vector<Polygon>;
    const Regions original{box};
    auto regions = original;
    const Polygon cutter{{1, .5, 2}, {3, .5, 2}, {3, 1.5, 2}, {1, 1.5, 2}};
    const auto subtract = [&](const Polygon& cut) {
        subtract_convex(regions, cut, up, 1.e-8, 1.e-8, 1.e-8);
    };
    subtract({{3, 3, 2}, {5, 3, 2}, {5, 4, 2}, {3, 4, 2}});
    check(regions == original, __LINE__);
    subtract({{3, 2, 2}, {5, 2, 2}, {5, 4, 2}, {3, 4, 2}});
    check(regions == original, __LINE__);
    subtract(reversed);
    check(regions == original, __LINE__);
    subtract({box[0], box[1], box[0]});
    check(regions == original, __LINE__);

    // 相交面积、边长平方恰好等于阈值时，都不足以扣除区域。
    const Polygon partial{{1, 1.5, 2}, {3, 1.5, 2}, {3, 2.5, 2}, {1, 2.5, 2}};
    subtract_convex(regions, partial, up, 0, 1, 0);
    check(regions == original, __LINE__);
    const Polygon unit{{1, .5, 2}, {2, .5, 2}, {2, 1.5, 2}, {1, 1.5, 2}};
    subtract_convex(regions, unit, up, 0, 0, 1);
    check(regions == original, __LINE__);
    // 两条直角边均被跳过，只剩 x+y <= 11。不能将远处的三角形当作整个半平面。
    const Polygon distant{{10, 0, 2}, {11, 0, 2}, {10, 1, 2}};
    subtract_convex(regions, distant, up, 0, 0, 1);
    check(regions == original, __LINE__);

    // 选择跳过短边时仍沿其余平面裁剪。倒角被省略后等同扣除完整矩形。
    const Polygon bevel{{.1, 0, 2}, {4, 0, 2}, {4, 2, 2}, {0, 2, 2}, {0, .1, 2}};
    subtract_convex(regions, bevel, up, 0, 0, .1);
    check(regions == original, __LINE__);
    const double footprint = subtract_convex(regions, bevel, up, 0, 0, .1, ShortEdges::Skip);
    check(regions.empty() && std::abs(footprint - 7.995) < 1.e-12, __LINE__);
    check(subtract_convex(regions, cutter, up, 0, 0, 0) == 2 && regions.empty(), __LINE__);
    regions = original;

    // 挖出内部矩形后，重复扣减不再损失面积。整块覆盖会移除所有剩余片。
    subtract(cutter);
    double remaining = 0;
    for (const auto& part : regions) {
        const double area = signed_area(part, up);
        check(area > 0, __LINE__);
        remaining += area;
    }
    check(regions.size() == 4 && std::abs(remaining - 6.) < 1.e-12, __LINE__);
    const auto pieces = regions;
    subtract(cutter);
    check(regions == pieces, __LINE__);
    subtract(box);
    check(regions.empty(), __LINE__);
    regions = {vertical};
    subtract_convex(regions, vertical, Point{1, 0, 0}, 1.e-8, 0, 0);
    check(regions.empty(), __LINE__);

    // 无效参数不改变待裁区域，输出不能沿用上一次计算结果。
    regions = original;
    for (Point normal : {Point{}, Point{0, 0, std::numeric_limits<double>::quiet_NaN()}}) {
        inside = outside = box;
        clip_halfspace(inside, normal, 1, 0, &outside);
        check(inside == box && outside.empty(), __LINE__);
        center = up;
        check(signed_area(box, normal, &center) == 0 && center == Point{}, __LINE__);
        subtract_convex(regions, cutter, normal, 0, 0, 0);
        check(regions == original, __LINE__);
    }
    outside = box;
    clip_halfspace(inside, up, 1, -1, &outside);
    check(inside == box && outside.empty(), __LINE__);
    outside = box;
    clip_halfspace(inside, up, -std::numeric_limits<double>::infinity(), 0, &outside);
    check(inside == box && outside.empty(), __LINE__);
    subtract_convex(regions, cutter, up, -1, 0, 0);
    subtract_convex(regions, cutter, up, 0, -1, 0);
    subtract_convex(regions, cutter, up, 0, 0, -1);
    check(regions == original, __LINE__);
    return failures != 0;
}
