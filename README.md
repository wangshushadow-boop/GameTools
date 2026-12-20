# GameTools

面向多款游戏的纯 C++20 静态库。模块接收普通数据，计算规则或算法结果。游戏项目管理引擎对象、网络权限、状态提交与存档。

**当前可用**　[建造](modules/building/README.md)支持接头吸附、占位检查、改建和蓝图批量放置。[结构破坏](modules/destruction/README.md)计算构件与接头耐久、有向支撑、简化分载和连锁脱落。[体素](modules/voxel/README.md)支持分块、批量编辑、范围命中、稀疏伤痕和跨块连通片。[背包](modules/inventory/README.md)支持堆栈转移和多物品批量增减。[空间数学](modules/math/README.md)提供双精度向量、对数螺线、四元数、归一化和旋转。

[合成](modules/crafting/README.md)、[装备](modules/equipment/README.md)和[属性](modules/attributes/README.md)可以组合制作、换装和属性预览。[资源](modules/resource/README.md)、[技能](modules/skill/README.md)、[任务](modules/quest/README.md)、[经济](modules/economy/README.md)和[掉落](modules/loot/README.md)提供采集、学习、交付、报价及整数票号抽样。星球分区仍在规划中。

[战斗](modules/combat/README.md)按输入快照计算混合伤害、穿透、护盾、治疗、格挡、招架、破防和削韧，并给出本步有效攻击时段。用[调参预览](examples/README.md#战斗调参和回放)比较窗口与消耗，用[双目标回放](examples/combat_sequence.cpp)验证多段命中和打断。

[动作](modules/action/README.md)支持多组互斥、标签准入、取消窗口、优先级打断、时间线、限时输入缓存和快照回退。游戏负责应用动画、位移和业务效果。

## 构建与测试

需要 CMake 3.20+、支持 C++20 的编译器和对应的构建工具。默认由 CMake 选择本机工具链，可用 GCC、Clang 或 MSVC。游戏工程自行指定与引擎匹配的工具链。每次执行 [build.cmake](build.cmake) 依次配置、编译、运行 CTest，通过后才安装。

| 构建内容 | 仓库根目录命令 | Linux 安装目录 |
| --- | --- | --- |
| 全部模块 | `cmake -P build.cmake` | `out/Linux/Release` |
| 建造、结构破坏与体素 | `cmake "-DONLY=Destruction,Building,Voxel" -P build.cmake` | `out/Linux/destruction-building-voxel-only/Release` |
| 建造与结构破坏 | `cmake "-DONLY=Destruction,Building" -P build.cmake` | `out/Linux/destruction-building-only/Release` |
| 结构破坏与体素 | `cmake "-DONLY=Destruction,Voxel" -P build.cmake` | `out/Linux/destruction-voxel-only/Release` |
| 仅背包 | `cmake "-DONLY=Inventory" -P build.cmake` | `out/Linux/inventory-only/Release` |
| 仅空间数学 | `cmake "-DONLY=Math" -P build.cmake` | `out/Linux/math-only/Release` |
| 仅结构破坏 | `cmake "-DONLY=Destruction" -P build.cmake` | `out/Linux/destruction-only/Release` |
| 仅建造 | `cmake "-DONLY=Building" -P build.cmake` | `out/Linux/building-only/Release` |
| 仅体素 | `cmake "-DONLY=Voxel" -P build.cmake` | `out/Linux/voxel-only/Release` |
| 仅合成与生产 | `cmake -DONLY=Crafting -P build.cmake` | `out/Linux/crafting-only/Release` |
| 仅属性 | `cmake -DONLY=Attributes -P build.cmake` | `out/Linux/attributes-only/Release` |
| 仅装备 | `cmake -DONLY=Equipment -P build.cmake` | `out/Linux/equipment-only/Release` |
| 仅战斗 | `cmake -DONLY=Combat -P build.cmake` | `out/Linux/combat-only/Release` |
| 战斗组合示例所需模块 | `cmake "-DONLY=Attributes,Combat,Skill,Action" -P build.cmake` | `out/Linux/attributes-combat-skill-action-only/Release` |
| 仅资源 | `cmake -DONLY=Resource -P build.cmake` | `out/Linux/resource-only/Release` |
| 仅技能 | `cmake -DONLY=Skill -P build.cmake` | `out/Linux/skill-only/Release` |
| 仅任务 | `cmake -DONLY=Quest -P build.cmake` | `out/Linux/quest-only/Release` |
| 仅经济与交易 | `cmake -DONLY=Economy -P build.cmake` | `out/Linux/economy-only/Release` |
| 仅掉落 | `cmake -DONLY=Loot -P build.cmake` | `out/Linux/loot-only/Release` |
| 仅动作 | `cmake -DONLY=Action -P build.cmake` | `out/Linux/action-only/Release` |

Windows x64 的安装路径将 `Linux` 换成 `Win64`。可在 `-P` 前加 `-DCONFIG=Debug` 切换配置。Linux 下可用 `CXX=clang++ cmake -P build.cmake` 选择编译器，也可用 `-DCMAKE_TOOLCHAIN_FILE=绝对路径` 指定工具链。脚本按配置、模块组合和显式工具链参数隔离构建缓存。同一平台、配置和模块组合共用安装目录，需要并存多套二进制时请用独立的 CMake 构建目录和安装前缀。

脚本在 `CXXFLAGS`、`LDFLAGS` 或 MSVC 的 `CL`、`_CL_` 改变时使用独立缓存。直接运行 `cmake -S ... -B ...` 时，CMake 只在首次配置时读取 `CXXFLAGS`，复用已有构建目录请显式传入 `-DCMAKE_CXX_FLAGS=...`。运行 `cmake -P tests/build_regression.cmake` 可独立验证缓存切换、快速浮点模式和同目录重装。

需要复测吸附边界、连通性和批量编辑，或查看各模块的性能数据时，可运行[安装包对照与计时](tests/verification/README.md)。日常构建无需 Python。

## 按需接入

`build.cmake` 的 `ONLY` 接受逗号分隔的组件名，按清单顺序生成目录。也可以逐项传 `-DGAMETOOLS_BUILD_<大写组件名>=OFF`，两种选择方式请分开使用。各模块开关默认开启，至少保留一项。关闭的模块不参与编译、测试和安装。静态库 `GameTools` 包含全部已启用模块的目标文件，可直接供非 CMake 工程链接。模块库和聚合库复用同一份编译结果。

安装时将实际写入的头文件和静态库路径及其 SHA-256 记录在 `lib/cmake/GameTools/installed.sha256`。同目录重装时，只清理记录中已不再使用且内容未变的文件。首次从无清单的旧版升级时，保留无法确认归属的旧文件。

| CMake 目标 | 静态库名（不含平台前后缀） | 用途 |
| --- | --- | --- |
| `GameTools::Inventory` | `GameToolsInventory` | 仅背包 |
| `GameTools::Math` | `GameToolsMath` | 仅空间数学 |
| `GameTools::Destruction` | `GameToolsDestruction` | 仅结构破坏 |
| `GameTools::Building` | `GameToolsBuilding` | 仅建造 |
| `GameTools::Voxel` | `GameToolsVoxel` | 仅体素 |
| `GameTools::Crafting` | `GameToolsCrafting` | 合成与生产 |
| `GameTools::Attributes` | `GameToolsAttributes` | 属性 |
| `GameTools::Equipment` | `GameToolsEquipment` | 装备 |
| `GameTools::Combat` | `GameToolsCombat` | 战斗 |
| `GameTools::Resource` | `GameToolsResource` | 资源 |
| `GameTools::Skill` | `GameToolsSkill` | 技能 |
| `GameTools::Quest` | `GameToolsQuest` | 任务 |
| `GameTools::Economy` | `GameToolsEconomy` | 经济与交易 |
| `GameTools::Loot` | `GameToolsLoot` | 掉落 |
| `GameTools::Action` | `GameToolsAction` | 动作 |
| `GameTools::GameTools` | `GameTools` | 全部已启用模块 |

[SafeInt](third_party/safeint/README.md) 只在实现文件中使用，MIT 许可随安装包放在 `share/GameTools/licenses/SafeInt.txt`。

安装后将 `CMAKE_PREFIX_PATH` 指向安装目录。下例要求安装包中必须包含数学模块。也可将第一行替换为 `add_subdirectory(../GameTools GameTools-build)` 直接从平级源码构建。两种方式均传递 C++20 要求。

```cmake
find_package(GameTools CONFIG REQUIRED COMPONENTS Math)
target_link_libraries(MyGame PRIVATE GameTools::Math)
```

[示例工程](examples/README.md)展示各模块的独立调用和联合用法。[双支点桥面](examples/build_bridge.cpp)将放置计划转换为支撑图，验证断开、修复、脱落和原址重建。[跨块切墙](examples/cut_wall.cpp)将编辑后的连通片映射到支撑图，验证开洞、切断、残件移交和修补。[首次出航](examples/first_journey.cpp)从零余额算到第一件自制装备，验证任务、库存与钱包的结算顺序。

[建筑战损示例](examples/README.md#建筑战损)展示双支点连廊、原位改墙与跨块破口、蓝图试放与接头超载。接口返回可复核的计划。库存、实例身份、残件生成与提交由调用方处理。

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
| [空间数学](modules/math/README.md) | 坐标、向量与四元数 | 对数螺线、归一化和向量旋转已实现 |
| [背包](modules/inventory/README.md) | 单堆栈转移、容量与堆叠规则 | 堆栈转移和批量增减已实现 |
| [合成与生产](modules/crafting/README.md) | 汇总需求、产出和缺料 | 已实现 |
| [属性](modules/attributes/README.md) | 合并固定值与基点修正，限幅 | 已实现 |
| [装备](modules/equipment/README.md) | 检查冲突槽位并列出卸装实例 | 已实现 |
| [战斗](modules/combat/README.md) | 命中、混合伤害与护盾、治疗、防御反应、攻击有效段 | 已实现 |
| [资源](modules/resource/README.md) | 有限采集与耗尽刷新 | 已实现 |
| [技能](modules/skill/README.md) | 学习与释放条件、成本和等待时间 | 已实现 |
| [任务](modules/quest/README.md) | 接单、累计、达标和交单 | 已实现 |
| [经济与交易](modules/economy/README.md) | 整单报价、费用与余额检查 | 已实现 |
| [掉落](modules/loot/README.md) | 权重总和与整数票号选择 | 已实现 |
| [动作](modules/action/README.md) | 组间互斥、优先级打断、时间线、输入缓存和快照回退 | 已实现 |
| [建造](modules/building/README.md) | 单件与批量施工计划 | 已实现姿态生成、接头容量、替换、拆除和蓝图配对 |
| [结构破坏](modules/destruction/README.md) | 耐久、支撑和脱落分组 | 已实现无向连通索引、有向衰减、整数分载及超载迭代 |
| [体素](modules/voxel/README.md) | 分块、局部编辑与连通性 | 已实现批量差量、六面连通、球柱选格与受损格映射 |
| [星球](modules/planet/README.md) | 球面坐标与地表分区 | 规划 |

## 模块约定

- 每个模块包含 `include/`、`src/`、`tests/` 和一份说明。公开头文件按 `gametools/<模块名>/` 组织，测试由根目录 [tests](tests/CMakeLists.txt) 注册。
- 跨模块空间数据统一使用 [空间数学约定](modules/math/README.md)。右手系，+X 向右、+Y 向上、−Z 向前，长度、时间和角度分别用米、秒和弧度。引擎坐标、单位与手性转换留在调用方。
- 对外明确输入范围、单位、结果、错误和状态归属。高频路径优先直接调用与只读视图，避免隐式分配、复制和全局状态。
- 只提取有实际复用价值的计算。保留引擎现有的物理、动画、调度与同步能力，不为兼容性再封装一套引擎。
- 新增模块时，在[模块清单](cmake/Modules.cmake)中用 `gametools_module` 登记模块名和源文件，并补齐测试。源文件路径相对于该模块的 `src/` 目录。各模块可独立验证，具体游戏的数值、资源和部署策略留在调用方。

## 研究资料

[文档索引](docs/README.md) · [Aftershock](docs/aftershock.md) · [专用服务器](docs/Dedicated-Server.md) · [Luanti](docs/Luanti.md)

`docs/` 保留原始研究与历史方案。涉及旧版 `common/`、`core/`、`gameplay/` 的相对链接可从[历史快照](https://github.com/wangshushadow-boop/GameTools/tree/e9ad5147cc79f51015d2231e0059bfc65b44fe41/docs)阅读。
