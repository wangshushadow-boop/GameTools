# 地貌

[GameTools](../../README.md) · `GameTools::Terrain` · Win64 Release 已验证

[密度测试](tests/field_test.cpp)对照八块交界处的直接采样与按影响范围筛选后的挖填结果，包含重复边界点。24 米区块及法线邻点的采样计时见[安装包验证](../../tests/verification/README.md)。

坐标和距离用米，`Point` 为按 X、Y、Z 排列的 `std::array<double, 3>`。游戏决定地貌路径、参数和叠加顺序。模块不保存状态，也不依赖球面网格。

## 空间路径与密度

[path.hpp](include/gametools/terrain/path.hpp) 的 `closest_on_path(p, path)` 求三维折线最近点。返回直线距离 `distance`、同坐标系的最近点 `closest`、线段起点下标 `segment` 和段内线性比例 `t`。单点可作为球心，此时段号和比例均为 0。允许重复点，等距时保留先遇到的段。若有多个控制点，可按 `t` 插值该段两端的洞穴半径。

[field.hpp](include/gametools/terrain/field.hpp) 负责高程、密度和笔刷范围。

| 接口 | 结果 |
| --- | --- |
| `falloff(d, w, strength)` | 令 `t = clamp(1 − d/w, 0, 1)`，返回 `strength × t²(3 − 2t)`。默认强度 1 可直接作为混合权重。正强度抬高地表，负强度压低地表。 |
| `shell_density(p, R, H)` | 星球局部位置 p 对应的密度 `D = 模长(p) − (R + H)`。负值为实体，零为边界，正值为空气。星心直接取 −R，可继续挖填。 |
| `brush_bounds(path, range)` | 取路径各轴最小值和最大值，向外扩张半径与插值带，得到供空间索引使用的保守包围盒。 |
| `apply_brush(D, d, range, brush)` | 范围内令 `B = d − range.radius`。挖洞用 `Brush::Dig` 取 `max(D, −B)`，填充用 `Brush::Fill` 取 `min(D, B)`。超过范围原样返回 D。组合值用于判断内外，不能作为到最近表面的精确距离。 |

非有限输入、空路径、负距离、负插值带、非正宽度或半径、非正的 `R + H` 以及无效操作均返回 `std::nullopt`。三维距离计算要求差值、平方和投影可表示。查询无动态分配，最近点和包围盒按路径点数线性扫描，其余运算为常数时间。

## 跨区块采样

1. 用 `BrushRange{radius, band}` 指定笔刷半径和额外插值带。包围盒和挖填共用这组参数。若半径沿路径变化，建盒用全程最大半径，逐点用插值半径。
2. 按包含法线差分邻点的采样范围查找候选，按固定顺序处理。同一星球坐标使用相同的完整路径和参数。包围盒只负责粗筛。
3. 对每个采样点用 `distance ≤ radius + band` 判定是否应用笔刷。插值带可以改变密度幅值，结算材料时只统计实体与空气之间的变化。带宽由调用方按采样间距和网格算法确定。

例如原密度 −5，笔刷半径 2 米，插值带 1.75 米。距洞轴 2.25 米处挖后为 −0.25，仍是实体。距洞轴 4 米处保持 −5，邻块即使跳过该洞穴也得到同一个值。

## 组合山脊、台地和洞穴

下面是调用方的组合示例，使用 [Planet](../planet/README.md) 的球面距离。山脊半宽 12 米，最高抬升 6 米。采样方向可以直接传入相对星心的位置。

```cpp
#include <gametools/planet/path.hpp>
#include <gametools/terrain/field.hpp>

std::optional<double> ridge_density(gametools::planet::Point p) {
    using namespace gametools;
    constexpr double radius = 100;
    constexpr planet::Point ridge[] = {{1, 3, -1}, {1, 3, 1}};
    if (p == planet::Point{}) return terrain::shell_density(p, radius, 0);
    const auto hit = planet::closest_on_path(p, ridge, radius);
    if (!hit) return std::nullopt;
    const auto height = terrain::falloff(hit->distance, 12, 6);
    if (!height) return std::nullopt;
    return terrain::shell_density(p, radius, *height);
}
```

- **台地**　在计算球壳密度前，取 `d = arc_length(p, center, R)`。距中心 8 米以内用 `tangent_height(p, center, R)` 覆盖自然高程。8 到 12 米之间以 `falloff(d − 8, 4)` 为权重，从自然高程向切平面高程插值。12 米以外保留自然高程。
- **洞穴**　先算球壳密度，再用 `terrain::closest_on_path` 和 `apply_brush` 开洞。这样同一径向的不同深度可以分别是洞顶、空气和洞底。见[开凿隧道示例](../../examples/terrain_cave.cpp)。
