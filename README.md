# GameTools

面向多款游戏的纯 C++20 静态库。模块接收普通数据，计算规则或算法结果。游戏项目管理引擎对象、网络权限、状态提交与存档。

**当前可用**　[背包模块](modules/inventory/README.md)支持同类物品在两个堆栈之间的转移计算。[调用示例](examples/README.md)展示了如何链接已安装的库。其余模块仅有设计和目录。

## 构建与测试

在仓库根目录运行 [build.cmake](build.cmake)。Windows 和 Linux 共用同一条命令，脚本依次配置、编译、运行 CTest，通过后才安装。默认构建 Release。

```sh
cmake -P build.cmake
cmake -DCONFIG=Debug -P build.cmake
```

| 平台 | 构建环境 | Release 静态库 |
| --- | --- | --- |
| Windows x64 | VS 2022 17.14、MSVC v143 14.44、Windows SDK，建议 CMake 3.31+ | `out/Win64/Release/lib/GameTools.lib` |
| Linux x86_64 | Clang 20.1.8、Make、CMake 3.20+ | `out/Linux/Release/lib/libGameTools.a` |

Linux 按顺序使用 `CXX` 指定的编译器、`LINUX_MULTIARCH_ROOT` 下的 x86_64 编译器或 PATH 内的 `clang++-20`、`clang++`。脚本会检查版本。Windows 与 WSL 共享源码时，在各自的终端执行。

构建缓存放在 `build/<平台>/<工具链>/<配置>/`，安装目录为 `out/<平台>/<配置>/`，其中包含 `include/gametools/` 和 `lib/`。切换编译器版本只需调整脚本顶部对应的平台配置。

库本身支持 CMake 3.20+ 和其他 C++20 编译器。源码集成可用 `add_subdirectory` 引入后链接 `GameTools::GameTools`，调用目标会继承 C++20 要求。自定义构建请为每套工具链指定独立的 `build/` 子目录。

## 和游戏项目一起使用

将 [GalaxyHaven](https://github.com/wangshushadow-boop/GalaxyHaven) 与 GameTools 放在同一父目录下，各自独立提交。游戏仓库记录依赖版本，负责构建和链接本库。Unreal 的 `Build.cs`、组件、GAS、物理和网络代码归游戏工程。未来 Godot 工程也可以从同一套源码为目标平台重新编译。

```mermaid
flowchart TD
    G["游戏项目"] --> E["引擎组件、场景与网络"]
    G --> A["游戏规则与权威提交"]
    A --> T["GameTools · 纯 C++ 计算"]
    U["独立单元测试"] --> T
```

## 模块索引

| 模块 | 计算范围 | 状态 |
| --- | --- | --- |
| [背包](modules/inventory/README.md) | 单堆栈转移、容量与堆叠规则 | 单堆栈转移已实现 |
| [装备](modules/equipment/README.md) | 装备槽匹配与替换规则 | 规划 |
| [战斗](modules/combat/README.md) | 伤害与减免公式 | 规划 |
| [合成与生产](modules/crafting/README.md) | 材料汇总与批次产出 | 规划 |
| [经济与交易](modules/economy/README.md) | 交易报价与收支计算 | 规划 |
| [任务](modules/quest/README.md) | 任务目标计数与状态转换 | 规划 |
| [建造](modules/building/README.md) | 吸附、占地与支撑判定 | 规划 |
| [结构破坏](modules/destruction/README.md) | 支撑关系与结构失稳 | 规划 |
| [体素](modules/voxel/README.md) | 分块索引与局部编辑 | 规划 |
| [星球](modules/planet/README.md) | 球面坐标与地表分区 | 规划 |

## 模块约定

- 每个模块包含 `include/`、`src/`、`tests/` 和一份说明。公开头文件按 `gametools/<模块名>/` 组织，测试由根目录 [tests](tests/CMakeLists.txt) 注册。
- 对外明确输入范围、单位、结果、错误和状态归属。高频路径优先直接调用与只读视图，避免隐式分配、复制和全局状态。
- 只提取有实际复用价值的计算。保留引擎现有的物理、动画、调度与同步能力，不为兼容性再封装一套引擎。
- 新增模块时同步维护 CMake 编译、头文件安装和测试。模块可以独立验证，具体游戏的数值、资源和部署策略留在调用方。

## 研究资料

[文档索引](docs/README.md) · [Aftershock](docs/aftershock.md) · [专用服务器](docs/Dedicated-Server.md) · [Luanti](docs/Luanti.md)

`docs/` 保留原始研究与历史方案。涉及旧版 `common/`、`core/`、`gameplay/` 的相对链接可从[历史快照](https://github.com/wangshushadow-boop/GameTools/tree/e9ad5147cc79f51015d2231e0059bfc65b44fe41/docs)阅读。
