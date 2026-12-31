# 星球

[GameTools](../../README.md) · `GameTools::Planet`

[球网测试](tests/grid_test.cpp)覆盖 0～7 级细分。[路径测试](tests/path_test.cpp)按四种半径对照赤道短弧解析结果，并检查内外两层包围盒。[球面测试](tests/sphere_test.cpp)覆盖极小非零夹角，防止对叉积直接平方导致下溢。以上用例已通过 Win64 Release 验证，定位计时见[安装包验证](../../tests/verification/README.md)。[选点测试](tests/sampling_test.cpp)另用直接计算的抽样键和单位球弦长对照结果。

球面上的位置用方向表示。星球局部坐标以星心为原点，右手系，长度用米。`Point` 为按 X、Y、Z 排列的 `std::array<double, 3>`。方向无需预先归一化。零方向、非有限输入、非正半径和无法表示的结果返回 `std::nullopt`。

## 距离和局部坐标

[sphere.hpp](include/gametools/planet/sphere.hpp) 中的计算不依赖分区精度。

| 接口 | 使用方式 |
| --- | --- |
| `radial_direction(p)` | 得到该点的局部上方。先按最大绝对分量缩放，避免直接求模时溢出。星心没有上方。 |
| `arc_length(a, b, R)` | 按 `R × atan2(模长(a × b), a · b)` 计算两方向在基准球上的短弧长度。对跖点相距 πR。 |
| `local_frame(c, forward)` | 原点为 c，+Y 沿径向，−Z 沿参考前方在切平面的投影，+X 向右。参考前方缺省为 (0, 0, −1)。平行时改选与径向最不平行的坐标轴。 |
| `frame.to_local(p)`、`frame.to_planet(q)` | 在星球坐标与局部坐标间变换位置。局部 Y 是点到切平面的有符号高差。 |
| `tangent_height(u, c, R)` | 计算径向射线与经过 c 的切平面交点相对基准球的高程。射线背向或近乎平行于平面时无解。 |

半径 100 米，台地中心取 (0, 100, 0)。铺到 (10, 100, 0) 时，局部高度仍为零，径向高程却应为 `√10100 − 100 ≈ 0.499` 米。用 [Terrain 的平滑权重](../terrain/README.md) 把台地边缘接回自然地形。

## 地表路径与影响范围

[sphere.hpp](include/gametools/planet/sphere.hpp) 的 `RadialRange{inner, outer}` 表示以星心为原点的径向闭区间，单位米。要求 `0 ≤ inner ≤ outer` 且 `outer > 0`，两端均有限。内径为零时覆盖实心球，内外径相等时只取一层球面。

`range.intersects_box(min, max)` 用闭盒到星心的最近与最远距离筛选地表，耗时 O(1)，无分配。传入包含法线邻域的采样盒。相切或仅有舍入误差时保留，坐标非有限、轴界倒置或径向区间无效时返回 `std::nullopt`。只有结果 `== false` 才能排除该球壳。深层洞道、人工填土和已有编辑需独立检查。

[path.hpp](include/gametools/planet/path.hpp) 用相邻方向间的短弧表示山脊、河谷和道路。两项查询都接受单点和重复点，拒绝空路径、无效方向和无法唯一定向的对跖段。对跖点之间可增加一个中间方向。

- `closest_on_path(u, path, R)` 比较端点和落在短弧内的垂足。`distance` 是基准球面距离，`closest` 是最近点的单位方向，`segment` 是线段起点下标，`t` 是段内弧长比例。沿途变化的高度或宽度可用 `std::lerp(values[segment], values[segment + 1], t)` 计算。等距时保留前段。单点返回段号 0 和比例 0，直接使用唯一的参数值。
- `path_bounds(path, R, half_width, range)` 返回以星心为原点的三维轴对齐包围盒。`half_width` 取非负的最大球面半宽，包含向两侧衰减的距离。`range` 指定路径影响的径向区间。

短弧可能拱出两个端点的包围盒。计算时先在单位球上按弓高和角宽扩张每段的端点盒，再按内外半径缩放。包围盒允许多选候选，精确影响仍按最近距离判断。径向区间应覆盖实际执行高程采样的全部深度。若全深度都使用地表起伏，内径应取 0。

见[山脊示例](../../examples/planet_ridge.cpp)。调用方将 `{box.min, box.max}` 交给 `math::AabbIndex` 建索引。查询区块时覆盖法线需要的外层采样点。地表半宽、包围盒和区块坐标均用米。

## 共享球面三角网

[grid.hpp](include/gametools/planet/grid.hpp) 的 `SphereGrid::build(n)` 从正二十面体出发，每级将一面分成四面，共边中点只创建一次。支持 0 到 7 级，超过上限返回空值。第 n 级有 `10 × 4ⁿ + 2` 个顶点和 `20 × 4ⁿ` 个面。顶点、面按固定遍历次序编号。

1. 按 `directions()` 的顶点顺序保存高程、降雨等连续量。不同字段可以共用一张网。
2. 用 `neighbors(i)` 取升序排列的共边邻点。原始 12 个顶点各有 5 个邻点，其余各有 6 个。越界返回空视图。
3. 用 `locate(u)` 找到面号和径向投影的三个重心权重。按 `triangles()[面号]` 的顺序对三个顶点值加权求和。共边、共点优先取较小面号。相邻面共用顶点值，避免分区交界处跳变。见[球面采样示例](../../examples/planet_grid.cpp)。
4. `max_chord() * R` 是实际半径为 R 时的最长边线段长度。建网时与邻接表一起计算，查询无需再次遍历。

网格构建的期望时间与存储量随面数线性增长。查询最多检查 20 个根面和每级 4 个子面。网格只读查询和球面函数不分配内存，路径查询和范围计算均按点数线性扫描。返回的视图借用网格存储。游戏负责生成参数、字段内容和区块调度。

## 球面坡度与最陡下降边

[slope.hpp](include/gametools/planet/slope.hpp) 的 `vertex_slopes(grid, radius_m, heights_m)` 按 `grid.directions()` 的顶点顺序接收高程，返回同序的 `VertexSlope` 数组。半径和高程均以米计。边坡度为高差绝对值除以基准球短弧长，坡度 0.25 表示每水平 4 米升降 1 米。

- `max_grade` 取所有邻边的最大绝对坡度，用于衡量地形起伏。局部最低点也可能很陡。
- `downhill` 只比较严格更低的邻点，返回邻点编号 `neighbor`、正坡度 `grade` 和短弧长 `length_m`。没有低邻点时为空。对称短弧的舍入误差按相对容差判为平局，优先取较小编号。搬运方向按真实高程决定，水系的下游另由 `drainage` 计算。

空球网、点数不符、非正或非有限半径、非有限高程及无法表示的边长或坡度返回 `std::nullopt`。每条共边只处理一次，时间与结果空间均为 O(顶点数)。见[坡度用例](tests/slope_test.cpp)和[球面示例](../../examples/planet_grid.cpp)。新增坡度与球壳范围查询待统一编译、测试和计时。

## 球网面积与汇流

[drainage.hpp](include/gametools/planet/drainage.hpp) 的输入和结果均按 `grid.directions()` 的顶点顺序排列。调用方选择出口、指定只外排区，并把降水换算为各点的产流量。

- `vertex_areas(grid, radius_m)` 将每个球面三角形的面积均分给三个顶点，返回各点累计面积（平方米）。总面积约为 `4πR²`。半径和各点面积都须为有限正数。
- `drainage(grid, cells, outlet)` 为每个顶点接收一份 `Catchment{height_mm, outflow_only, runoff_l, area_m2}`。本地面积可直接取自 `vertex_areas`，即使产流为零也要传入有限正面积。从出口反向填洼，排水高程相同时编号小的点先出队。只外排区由边缘向内分层，普通点不能向其中排水。
- 返回的 `Flow` 含直接下游编号 `downstream`、累计升数 `liters` 和汇水面积 `area_m2`（平方米）。水量和面积均从本地值起算，按出队逆序累加到下游。只有出口的 `downstream` 为空。点数不匹配、出口越界或只外排、产流为负、面积无效、无法全部汇入、累计升数超出 `int64_t` 或累计面积非有限时返回 `std::nullopt`。

设顶点数为 N，面积计算耗时 O(N)，汇流耗时 O(N log N)，均需 O(N) 空间。见[面积、水量守恒与边界测试](tests/drainage_test.cpp)。新增汇水面积待统一验证。

## 加权顺序与球面间距

[sampling.hpp](include/gametools/planet/sampling.hpp) 把候选顺序和占用检查分开。调用方按稳定的唯一编号分配独立均匀的 32 位票号，按返回顺序逐点检查间距和业务条件，只有实际采用的方向才加入占用表。

- `weighted_order(sites)` 对每个正权点取 `u = (ticket + 0.5) / 2³²`，在对数域按 `−ln(u) / weight` 升序排列，等分时编号小的在前。返回编号，输入次序不影响结果。零权跳过，空表或全零返回有效空序列。重复编号（含零权点）、负权和非有限权重返回空值。时间 O(n log n)，额外空间 O(n)。
- `meets_spacing(direction, occupied, radius_m, gap_m)` 检查每个已占方向的基准球短弧距离是否达到下限，允许恰好等于下限和无占用。半径须为有限正数，间距须有限且在 [0, πR] 内，所有方向须可归一化。非法输入返回空值，过近返回 `false`。时间 O(n)，无分配。
