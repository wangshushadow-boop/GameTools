# 地形生成、噪声与随机序列

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 三个可以分开验证的问题

| 需求 | 入口 | 只取什么 |
| --- | --- | --- |
| 给定状态得到可重复的随机序列 | [PcgRandom 初始化](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L54)、[取值](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L69)、[读写状态](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L160) | 若要复现原序列，分别检查初始状态、流参数、范围映射和调用顺序 |
| 在连续世界坐标上求地形值 | [noise2d 和 noise3d](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L174)、[邻点取值](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L249) | 数值算法可以单独评估。若无需兼容原世界，先比较[独立噪声库](https://github.com/Auburn/FastNoiseLite) |
| 生成完整可玩的地形 | [MapgenV7::makeChunk](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L299) | 选择地表、群系、洞穴、矿脉等真正需要的步骤，不直接复制整个生成器 |

## 从种子到地图

[生成区域准备](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L201)按照 chunksize 计算块范围和外围工作区。V7 使用完整区域的起点和种子[派生块种子](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L318)，算法见 [getBlockSeed2](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen.cpp#L228)。基础地形之后，按开关处理群系、洞穴、[矿物与装饰](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L353)，后续还有液体与光照。地形高度相同不意味着资源位置和最终方块也相同。

若保留原算法，不能只记录世界种子。生成器版本、区域原点、块尺寸、启用步骤和内容定义都会影响结果。游戏可以给地形、装饰和掉落分别分配随机序列，避免新增装饰抽取改变掉落。使用全局采样坐标和稳定边界策略，减少相邻区域接缝。

## 版本切换案例

旧版本生成的区域 A 已有玩家建筑，新版本首次生成相邻区域 B。建议先按保存的生成版本恢复 A，再应用已保存的玩家修改。B 是否沿用旧算法、如何衔接边缘由游戏决定。若旧算法无法再提供，迁移前需要保存足以重建 A 的完整数据，不能直接覆盖已编辑区域。

## 可复现验收

- [原点基准](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_noise.cpp#L53)中 `noise2d(0, 0, 0)` 期望约为 −0.281791，允许误差 0.00001。上游还包含[二维、三维和批量样本](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_noise.cpp#L36)。这些数值仅适用于声称兼容该算法的实现。
- [随机序列测试](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_random.cpp#L92)与[范围测试](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_random.cpp#L110)分别核对序列和区间。另做一次保存状态、继续抽取、恢复并重放的对照。
- 对照[群系](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapgen.cpp#L45)和[地图边界](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapgen.cpp#L129)。改变区块请求顺序、后台完成顺序和坐标符号，比较重叠边界、已保存的玩家修改和生成耗时。
