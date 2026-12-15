# 区块坐标、邻域和生成范围

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 先区分三个尺度

| 名称 | Luanti 中的含义 | 移植时的取舍 |
| --- | --- | --- |
| Node | 地图中的一个格子 | 网格坐标可用于放置建筑，无需包含体素内容 |
| MapBlock | 本版本[每边 16 格](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/constants.h#L64)的地图块 | 可用作缓存与保存的单位，大小属于具体布局 |
| Mapgen chunk | [生成参数决定的一组地图块](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L204)，计算时还有额外边界 | 不要让一次请求、一次生成、一次发送固定成相同范围 |

## 负坐标是最容易遗漏的边界

[getContainerPos](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/util/numeric.h#L33)对负值修正后再做整数除法。[getContainerPosWithOffset](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/util/numeric.h#L72)的局部位置使用位掩码，这种快捷方式依赖边长是 2 的幂。通用接口若允许任意正边长，应按向下取整计算块号，再由原坐标减去块起点得到局部位置。中间计算应能容纳极值。

| 世界坐标 | 边长 | 块号 | 局部位置 |
| ---: | ---: | ---: | ---: |
| -17 | 16 | -2 | 15 |
| -16 | 16 | -1 | 0 |
| -1 | 16 | -1 | 15 |
| 0 | 16 | 0 | 0 |
| 15 | 16 | 0 | 15 |
| 16 | 16 | 1 | 0 |
| -11 | 10 | -2 | 9 |

最后一行是扩展验收，不代表 Luanti 默认采用边长 10。所有轴都应满足“块号 × 边长 + 局部位置 = 世界坐标”，且局部位置落在零到边长减一之间。不同世界即使坐标相同也要使用不同缓存键。

## 复用邻近位置而非整张地图

[FacePositionCache](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/face_position_cache.cpp#L13)按距离缓存立方体外层的相对坐标。[距离 1](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/face_position_cache.cpp#L31)先列出面邻居，再列出棱和角。客户端选择候选块时[读取该列表](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L256)。多个观察者可共享偏移表，各自的过滤结果与发送进度仍需隔离。

距离 0 只有原点。正距离 d 的外层数量为 `(2d+1)³ − (2d−1)³ = 24d²+2`。距离 1、2、3 分别应有 26、98、218 个不同位置。缓存所有半径的总量随最大距离立方增长。建议只缓存常用半径，超出预算时比较现场生成，按实际查询测量锁等待。

**验收**　去重后数量不变，每个偏移的三个轴绝对值最大值等于 d。负坐标中心平移后再反向还原。只需二维格子的游戏应使用二维邻域，避免扫描无效高度。
