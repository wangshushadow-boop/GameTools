# 地貌

[GameTools](../../README.md) · `GameTools::Terrain` · 路径与密度已通过 Win64 Release 验证，土层与水文待统一验证

[密度测试](tests/field_test.cpp)对照八块交界处的直接采样与按影响范围筛选后的挖填结果，包含重复边界点。24 米区块及法线邻点的采样计时见[安装包验证](../../tests/verification/README.md)。

坐标和距离用米，`Point` 为按 X、Y、Z 排列的 `std::array<double, 3>`。游戏决定地貌路径、参数和叠加顺序。模块不保存状态，也不依赖球面网格。

## 土层与水文

[流域示例](../../examples/planet_basin.cpp)展示球面上的调用顺序。先沿真实下降边搬运表土，再按新高程排水。用下切前的坡度和汇水面积求地形湿度，最后沿排水路径切河槽。平面地形也可直接传入同样的面积、坡度和目标下标。

### 一轮坡面搬运

[soil.hpp](include/gametools/terrain/soil.hpp) 的 `soil_deltas(cells, limits)` 按数组下标返回每点厚度变化 `ΔT`，单位米。把同一变化量加到地表高程和土厚上，基岩高程保持不变。输入只读，保护点不收不送，调用方负责把需要保护的插值边界也标出。

1. 每点传入面积、地表高程、土厚和可选的真实下降边。使用 [Planet](../planet/README.md#球面坡度与最陡下降边) 时取 `downhill` 的邻点和正坡度。平地和谷底留空。坡度是高差与水平距离的比值。
2. 坡度超过 `stable_grade` 才提出搬运，厚度取 `rate_m × 超额坡度`、现有土厚、`max_step_m` 和距最低高程余量的最小值。乘来源面积后按立方米汇总。
3. 目标按旧状态下的剩余土厚和最高高程余量限制接收量，所有来源采用同一接收比例。被拒绝的土留在原地，本轮新收到的土不会继续下传。20 平方米送出 0.1 米表土时，50 平方米的坡脚接收全部 2 立方米后只升高 0.04 米。

面积须为有限正数，土厚范围为 `[0, max_soil_m]`，高程范围为 `[min_height_m, max_height_m]`。系数和单步上限非负。空数组、非有限值、无效限值、越界初态、无效下降边或无法表示的搬运量返回 `std::nullopt`。时间和额外空间均为 O(N)。量化前按 `Σ(面积 × ΔT) ≈ 0` 核对守恒。见[搬运用例](tests/soil_test.cpp)。

### 河槽和地形湿度

[hydrology.hpp](include/gametools/terrain/hydrology.hpp) 的两项标量查询均为 O(1)，不分配内存。参数必须有限，非法输入或不可表示的中间结果返回 `std::nullopt`。见[水文用例](tests/hydrology_test.cpp)。

- `river_incision(q, grade, channel)` 返回河槽中心目标深度（米）。`q` 是同一时段的累计水量除以成河阈值，须非负。低于 1 返回零，达到阈值时取 `min(最大深度, 基础深度 + 侵蚀系数 × qᵐ × max(0, grade)ⁿ)`。两指数为正，深度和侵蚀系数非负，基础深度不能超过最大深度。坡降取实际地表高差除以到下游的距离。平坦或逆坡段仅保留基础深度。调用方按横断面衰减，交汇处取最大值，再按高程余量限制实际下切。切除的土不参与坡面搬运守恒。
- `topographic_wetness(A, B, grade, range)` 返回地形湿度指数和相对湿润度。A 为本地面积，B 为含本地的累计面积，单位平方米，要求 `B ≥ A > 0`。坡度取非负区域坡度，下限 ε 为正。按米计的比汇水面积为 `B / √A`，指数为 `ln((B / √A) / max(grade, ε))`。指数从 `dry_index` 到 `wet_index` 平滑映射到 0～1，两阈值严格递增。调用方结合降雨、可用水量和岸带权重决定实际湿度。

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
