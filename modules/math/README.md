# 空间数学

[GameTools](../../README.md) · [向量与旋转](include/gametools/math/space.hpp) · [基础几何](include/gametools/math/geometry.hpp) · [空间索引](include/gametools/math/aabb_index.hpp) · [向量测试](tests/space_test.cpp)

模块提供双精度向量、对数螺线、四元数、归一化、向量旋转、基础几何和静态 AABB 空间索引。调用方负责选择坐标原点、统一局部或世界空间，并在引擎边界转换数据。

## 坐标与单位

- 使用右手系，+X 向右，+Y 向上，−Z 向前。采用米、秒、弧度，速度用米/秒，单位方向无量纲。
- `Vec3{x, y, z}` 默认为零向量。`Quat{x, y, z, w}` 的实部为 `w`，默认值 `{0, 0, 0, 1}` 表示恒等旋转。所有分量均为 `double`。
- 使用右手主动旋转。绕单位轴 `u` 旋转 `θ` 时，四元数的向量部为 `u * sin(θ / 2)`，实部为 `cos(θ / 2)`。例如绕 +Y 旋转 π/2，前方 (0, 0, −1) 转向左方 (−1, 0, 0)。

## 整数区间映射

[`map_u32(sample, low, high)`](include/gametools/math/range.hpp) 取 32 位无符号样本与区间宽度乘积的高 32 位，再加下界。支持整个 `int32_t` 闭区间，反向区间返回 `std::nullopt`。样本由调用方提供。区间宽度无法整除 2³² 时，各桶的样本数最多相差一个。见[分桶边界测试](tests/range_test.cpp)。

## 基础几何

[`geometry.hpp`](include/gametools/math/geometry.hpp) 的输入按三轴顺序排列，同一次计算使用相同的坐标系和长度单位即可。运算不分配堆内存。调用方选择交叠深度阈值，保证距离及其平方在 `double` 可表示的尺度内。见[几何边界用例](tests/geometry_test.cpp)。

- `Aabb::valid()` 要求所有分量有限且各轴下界不超过上界。`intersects(other)` 将面、棱和顶点接触视作相交。平面、线段或点也可作为查询盒。
- `volume_intersection(other, min_depth)` 返回交集盒，要求三轴重叠长度都严格大于非负阈值。阈值默认零，仅接触时返回空值。
- `distance_squared(point)` 返回点到盒的最短距离平方。盒内及边界为零，非法输入返回正无穷。
- `segment_sphere_entry(center_from_start, unit_direction, length, radius)` 接收球心相对起点的位移和调用方提供的单位方向，返回闭线段上首次接触的距离。起点在球内时返回零，未命中时返回空值。等距目标的优先级由调用方决定。

相交查询遇到无效盒或非有限输入时返回 `false` 或空值。长度、半径和交叠深度阈值必须非负。零长度线段按起点判定，仍须提供单位方向。

## 凸多边形与区域差集

[`polygon.hpp`](include/gametools/math/polygon.hpp) 是 C++20 头文件模板，已通过 Win64 Release 单元测试。轮廓由按边界顺序排列的有限三维点组成，首点不必重复。可直接用 `std::vector<std::array<double, 3>>`。其他支持下标、遍历和移动的轮廓容器可特化 `polygon_storage` 的 `size` 与 `append`，直接使用原顶点。各点应处于同一坐标系，运算使用调用方编译单元的浮点选项。

- `clip_halfspace` 原地保留满足 `dot(normal, p) <= limit` 的半空间。可同时将另一侧写入独立轮廓。容差带内的点由两侧共享，边跨过整个容差带才插入交点。使用单位法线时，容差采用坐标长度单位。
- `signed_area` 沿单位法线计算有向投影面积，可同时输出三维形心。调换绕序改变面积符号，投影面积为零时形心置零。
- `subtract_convex` 从一组正向凸片中扣除正向凸裁片，逐边保留外侧片。交集面积未超过阈值时保留原轮廓。返回值为裁片自身超过阈值的投影面积，区域已空或重叠时也能独立统计该裁片。无效参数、反向和零面积裁片返回零。

距离容差、最小投影面积和最短投影边长平方分别传入。重复点不产生边。非零短边默认阻止本次扣减，避免遗漏半平面后切掉无关区域。仅在确实需要按剩余边界裁剪时使用 `ShortEdges::Skip`。见[裁剪、形心与差集用例](tests/polygon_test.cpp)。

## 有向包围盒与接触几何

[`obb.hpp`](include/gametools/math/obb.hpp) 和 [`polygon.hpp`](include/gametools/math/polygon.hpp) 提供 C++20 模板，已通过 Win64 Release 单元测试。见[有向盒与接触边界用例](tests/obb_test.cpp)。几何量使用同一坐标系和长度单位，容差由调用方指定。

- `Obb<>(low, high)` 从局部上下界构造实体。非有限坐标、倒置或零厚度得到空盒。默认点为 `std::array<double,3>`，轮廓为点向量。自定义轮廓需支持按四个顶点初始化和 `polygon_storage`。用 `transform(position, direction)` 同时变换顶点和外法线，两个映射使用相同的刚体旋转，只有顶点加平移。`faces()` 按局部 −X、+X、−Y、+Y、−Z、+Z 返回六个只读面。
- `penetrates(other, tolerance, min_axis_squared)` 用六条面法线和九条边叉积检查穿插。轴长平方不超过阈值时跳过该轴，阈值范围为 `[0,1)`。任一有效轴上，一盒的投影上界小于等于另一盒下界加距离容差，就没有穿插。
- `intersection_bounds(other, epsilon)` 双向裁剪六个面，返回实际交集顶点的轴对齐包围盒。仅接触时也可能返回零厚度边界。需要正体积时先调用 `penetrates`。`clip(loop, epsilon)` 原地保留盒内的凸轮廓。`axis_rectangle<Ring>(low, high, axis, level, positive)` 按指定轴、位置和法线朝向生成截面，法向允许零厚度。
- `ConvexFace` 由单位外法线和按右手定则绕行的凸轮廓组成。`contains_projection` 检查点的投影是否在轮廓内或距边界不超过容差，点到面距离另行判断。
- `intersect_opposed_faces` 要求两法线点积不超过 `-1 + normal_slack`，且第二个面的所有顶点到第一个平面的距离均不超过容差。沿第二个面的各边裁剪第一个面，保留第一个面的绕序。使用 `signed_area` 筛选所需面积。
- `share_edge` 检查一条边的两端到另一条边所在直线的距离，再判断投影重叠长度是否严格大于容差。仅角点相遇时返回 `false`。共边和相向面裁剪都跳过零长边及长度平方小于阈值的参考边。

上述计算沿用调用方编译单元的浮点选项。可复用变换后的六个面和调用方的内联轮廓存储。本次未测量高频查询耗时。

## 规则格网范围查询

[grid.hpp](include/gametools/math/grid.hpp) 按连续空间查询等边立方块。原点是格网顶点，边长 `edge` 与输入坐标同单位。块键 `GridKey` 是按 X、Y、Z 排列的三个有符号 64 位整数，可直接传给 [Voxel 的采样范围查询](../voxel/README.md#共享格点与采样范围)。两个模块可以独立使用。

- `grid_range(bounds, edge, margin)` 返回闭盒覆盖的最小和最大块键。各侧外扩量 `margin` 默认为零。每轴范围为 `ceil((min − margin) / edge) − 1` 到 `floor((max + margin) / edge)`，含两端。实现按格面到原端点的距离复核边界。可用于移动扫掠盒或施工区域的粗筛。
- `range.cell_count(limit)` 检查三轴闭区间的枚举预算，返回格子数。超出上限返回空值，空区间返回零。
- `query_grid_sphere(center, radius, edge, max_candidates, hits)` 先求球的外接盒范围，再用点到块闭盒的最短距离平方筛选。相切也命中。成功时返回 `true`，用按 X、Y、Z 字典序排列且不重复的 `{key, distance_squared}` 覆盖输出。只查一次最大半径即可用各层半径的平方区分远近。

闭盒用于查找所有接触块。半径为零时，点在块内、共享面、棱、角上分别命中 1、2、4、8 块。若只需一个单元的归属块，用 `voxel::split_cell`。见[联合示例](../../examples/chunk_region.cpp)。

拒绝非有限值、倒置盒、非正边长、负半径或负外扩量。为保证相邻格面可分辨，外扩后各端点除以边长的绝对值必须小于 2⁵²，格面坐标必须有限。非零半径的平方应为正规有限数。范围查询失败返回 `std::nullopt`。球查询还会在枚举前检查外接盒的候选总数，超出 `max_candidates` 或输出容器容量上限时整批拒绝。返回 `false` 时保留原输出。

求闭盒范围为常数时间。球查询按候选数线性遍历，只使用调用方的输出数组，预留容量可复用。见[边界与逐块扫描对照用例](tests/grid_test.cpp)，尚未测量热点耗时。

## 静态 AABB 空间索引

[`AabbIndex`](include/gametools/math/aabb_index.hpp) 与基础几何共用 `Aabb` 和闭区间相交判断。建树和查询入口验证输入，树内遍历只比较边界。

- `AabbIndex(std::move(boxes))` 接管盒数组，`index[i]` 按原下标读取，`index.size()` 返回原数组长度。查询跳过坐标非有限或任一轴上下界倒置的盒，其余下标保持不变。输入超过 `INT32_MAX` 个盒时不建树。
- `index.region()` 返回有效盒的总包围盒，空树返回 `std::nullopt`。`box.expanded(margin)` 将各轴两端向外扩展指定距离。
- `index.find(query, hits, before)` 清空并复用 `hits`，按升序写入小于 `before` 的所有命中原下标。省略上界时查询全部，查询盒无效时结果为空。并发只读查询各自提供输出数组。
- `index.reserved_bytes()` 统计盒、下标和树节点数组的预留内存，不含调用方的输出数组。见[逐盒扫描对照用例](tests/aabb_index_test.cpp)。

## 向量与旋转

`logarithmic_spiral_at_radius(r, r0, growth, phase)` 在 XY 平面上返回 `Vec2{r cos θ, r sin θ}`，其中 `θ = phase + ln(r / r0) / growth`，从 +X 轴逆时针计弧度。两个半径使用相同单位，均须大于零。增长率可正可负，不能为零。相位默认为零。参数或角度非有限时返回 `std::nullopt`。采样位置和间隔由调用方决定。见[螺线测试](tests/spiral_test.cpp)。

`normalized(Vec3)` 与 `normalized(Quat)` 对有限非零输入返回单位向量或单位四元数。全零或任一分量非有限时返回 `std::nullopt`。当输入整体极小时，先按位取出次正规数的有效位，再等比例放大所有分量，避免快速浮点环境将其视为零。此过程不修改调用线程的浮点设置。若业务需要忽略微小位移，由调用方按实际尺度设定阈值。

`rotate(Quat, Vec3)` 先归一化四元数，再旋转向量并保留长度。零向量可以旋转。四元数无效、向量输入或计算结果含非有限分量时返回 `std::nullopt`。所有计算按值传入和返回，无共享状态。

数学实现和边界测试单独使用精确浮点选项，调用方和其他模块可继续启用快速浮点优化。若绕过 CMake 直接编译源码，建议为本模块的实现文件指定 `-fno-fast-math` 或 MSVC 的 `/fp:precise`。快速模式下 `space.cpp` 额外检查 IEEE 754 指数位，避免编译器跳过非有限值检查。

### 旋转合成与正交朝向

[`rotation.hpp`](include/gametools/math/rotation.hpp) 的 `multiply(a, b)` 先应用 b 再应用 a。`conjugate(q)` 对单位四元数给出逆旋转，`mirror_y(q)` 给出 Y 轴取反后的换基结果。`rotate_unit` 只用于已保证单位旋转和有限中间量的输入。

24 个正交朝向可用 `orthogonal_rotation(index)` 取得四元数，用 `rotate_orthogonal(index, v)` 直接置换坐标轴和符号。整数类型须能表示各分量及其相反数。`compose_orthogonal(left, right)` 先右后左。`orthogonal_index` 和 `orthogonal_turns` 在轮换序号与朝向编号间转换，均以 24 为周期。见[旋转测试](tests/rotation_test.cpp)。

## 临界阻尼弹簧

[`spring.hpp`](include/gametools/math/spring.hpp) 的 `critical_tension` 计算单向绳索拉力。伸长和分离速度取正，角频率用弧度/秒，长度、速度和力使用同一单位制。刚度为 `mω²`，临界阻尼系数为 `2mω`。松弛、合力为推力或输入无效时返回零，超过 `force_limit` 时截断。见[弹簧测试](tests/spring_test.cpp)。

## 在调用方换算坐标

设正交矩阵 `B` 将源坐标轴映射到本模块的坐标系，`s` 为每个源长度单位对应的米数。两边原点重合时，位置和位移按 `s * B * v` 换算，单位方向只应用 `B * v`。原点不同时，仅对位置加上源原点在目标空间中的坐标。

若源四元数也采用上述主动旋转约定，换基后的旋转矩阵为 `B * R * transpose(B)`。等价地，将四元数向量部变换为 `det(B) * B * (x, y, z)`，保持 `w` 不变。切换左右手系时 `det(B) = -1`。验证转换时，应检查先旋转后换基与先换基后旋转的结果在误差范围内一致。
