# 从构建目标判断提取成本

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 先检查构建方式

[根 CMake](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/CMakeLists.txt#L7)声明项目与 C++17 基线。[通用源集](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/CMakeLists.txt#L492)和[服务端源集](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/CMakeLists.txt#L584)由工程组合。另有 [EngineCommon 对象目标](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/CMakeLists.txt#L639)与[服务端可执行目标](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/CMakeLists.txt#L802)。对象目标依赖生成步骤，不能因为名字带 Common 就当成已经独立发布的通用 SDK。

## 文件级依赖抽查

| 入口 | 本次看到的直接依赖 | 实验时应隔离什么 |
| --- | --- | --- |
| [FacePositionCache](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/face_position_cache.h#L7)与[实现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/face_position_cache.cpp#L5) | 向量、整数别名、互斥工具、静态缓存 | 坐标类型、缓存归属、距离上限。若算法重写更简单，只保留行为测试 |
| [noise.h](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.h#L28)与[noise.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L26) | 引擎向量、异常、字符串、调试与数值工具 | 单独追踪整数噪声、随机序列的依赖，避免把整份头文件带入 Common |
| [NodeTimerList](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.h#L42)与[序列化实现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.cpp#L5) | 坐标、日志、地图块常量与二进制格式 | 把按键索引和按时排序留在时间模块，格式转换留在存储边界 |
| [MapBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.h#L7) | 节点、静态对象、元数据、计时器及修改状态 | 只需要空间分区时保留坐标和内容接口。避免连带迁入旧存档格式 |
| [EmergeThread 所在源文件](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L7) | 服务端环境、地图、群系、矿物、脚本、序列化和线程 | 按请求合并、资源预算和迟到结果分别提取行为 |
| [Inventory](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L5) | 物品定义、旧材料编号映射、字符串及序列化 | 只引用堆叠、剩余量及容量场景，项目自己定义物品与保存格式 |

此表是第一层依赖抽查。只在编译某一小段代码时，才知道哪些传递定义、宏和符号必须提供。移除头文件或改命名空间不能证明实现已经独立。

## 许可记录要具体到文件

- [根许可证](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/LICENSE.txt#L114)给出引擎源码的总体说明。抽查的 [MapBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L2)、[节点计时器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.cpp#L2)、[位置缓存](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/face_position_cache.cpp#L2)与[库存](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L2)都标有 LGPL-2.1-or-later。
- [noise.cpp 文件头](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.cpp#L1)和[noise.h 文件头](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/noise.h#L1)列出 BSD 两条款形式的再分发条件。应保留原文并核对拟取实现、附带头文件、测试和第三方代码各自的声明。不能据此覆盖整个地形目录。
- 如进入实际分发，按[上游许可及交付边界](../../luanti-integration.md#许可与维护边界)另查源码、改动、重新链接等要求。以上仅记录观察，不作整包许可兼容结论。

## 最小提取实验

从一个函数和输入输出样本开始，列出必需类型、内联实现、链接符号和运行时服务。在未配置 Luanti 目录、未链接 Lua 的独立程序中验证，再对比原版结果。若引入一个工具函数需要初始化完整服务器或复制大批类型，停止提取，转向独立库或复用行为。
