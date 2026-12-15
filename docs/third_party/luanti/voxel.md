# 体素存储与编辑

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 何时需要这一层

只需要占地判断时，区块键与建筑覆盖格通常足够。需要挖洞、堆积、保存任意形状的局部修改时，再比较体素存储。体素内容、实体行为和渲染网格可以有不同的生命周期。

[MapNode 定义](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapnode.h#L119)包含 16 位内容字段和两个 8 位参数。按这三个字段计算，每格 4 字节，每边 16 格时有 4,096 格，原始内容约 16 KiB。这个估算没有包括元数据、对象、缓存、分配器和网格，也不能推导实际网络包或存档大小。

## 均匀块与密集块

**适用范围**　本次提交在[收缩入口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L253)检查是否为客户端。客户端直接返回，源码注释提及块数据的并发访问问题。以下单值存储分析适用于允许收缩的路径。若另行设计客户端压缩，必须先处理读取期间更换底层数组的生命周期。

[MapBlock 的分配路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L236)支持缩减到单个节点。[均匀性检测](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L258)逐项比较，遇到差异即可结束。编辑时可通过[展开路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L279)恢复完整数组。整片空气和整片石头都可能只需保存一个值。扫描是否重新变为均匀有成本，建议在合适的整理时点进行。

| 操作 | 期望表示 | 校验 |
| --- | --- | --- |
| 完全相同的区域 | 单值 | 每个位置都能读到同一内容 |
| 修改一个角落 | 展开或等价的局部修改记录 | 只有该位置改变 |
| 将角落改回原值 | 可再次压缩 | 压缩前后所有位置等价 |
| 替换格子中的容器 | 节点内容与关联数据一起检查 | 不能无意保留原容器权限和库存 |

## 批量操作

[VoxelArea::index](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/voxel.h#L267)以最小角为原点，按 X、Y、Z 的跨度将位置换成线性下标。X 连续，Y 跨一行，Z 跨一层。仅比较线性下标是否落在数组内无法判断三个轴都合法，越界 X 可能落入下一行。

建议复制一个小工作区域进行批量修改，明确边界与回写范围。异步编辑完成后重新核对区域版本，避免覆盖新改动。体素使用紧凑存储，需要持续行动的对象再单独交给 ECS。

**上游用例**　[均匀块](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapblock.cpp#L58)、[区域包含](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_voxelarea.cpp#L161)与[批量回写](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_voxelmanipulator.cpp#L106)。再补充负原点、跨区角落和旧工作副本回写被拒绝的用例。
