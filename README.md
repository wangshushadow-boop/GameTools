# GameTools

面向多款游戏的纯 C++20 静态库。模块接收普通数据，计算规则或算法结果。游戏项目管理引擎对象、网络权限、状态提交与存档。

**当前可用**　[建造](modules/building/README.md)支持定长选料与拼接、接头吸附、占位检查、改建、蓝图批量放置、拖建阵列和层级组合编辑。[结构破坏](modules/destruction/README.md)计算构件与接头耐久、有向支撑、简化分载和连锁脱落。[体素](modules/voxel/README.md)支持分块、批量编辑、范围命中、稀疏伤痕和跨块连通片。[背包](modules/inventory/README.md)支持堆栈转移、多物品批量增减和多格整理。[空间数学](modules/math/README.md)提供双精度向量、对数螺线、四元数、归一化和旋转。静态 AABB 空间索引、包围盒相交、线段与球体求交、点到盒距离、凸多边形裁剪与差集、有向面积和形心、[有向包围盒与接触几何](modules/math/README.md#有向包围盒与接触几何)已通过 Win64 Release 单元测试。

[合成](modules/crafting/README.md)、[装备](modules/equipment/README.md)和[属性](modules/attributes/README.md)可以组合制作、换装和属性预览。独立成品仓使用 `quote_batches` 一次核算最大批数、整批耗料和拒绝原因。[资源](modules/resource/README.md)、[技能](modules/skill/README.md)、[任务](modules/quest/README.md)、[经济](modules/economy/README.md)和[掉落](modules/loot/README.md)提供采集、学习、交付、报价及整数票号抽样。

[星球](modules/planet/README.md)提供球面路径、局部坐标、三角分区、加权选点和[球网面积与汇流](modules/planet/README.md#球网面积与汇流)。[地貌](modules/terrain/README.md)提供空间路径、地表起伏、三维密度和有限范围挖填。两者可独立启用，也可用[空间索引筛选山脊](examples/planet_ridge.cpp)。新增[球面坡度与最陡下降边](modules/planet/README.md#球面坡度与最陡下降边)、球壳范围查询、累计汇水面积和[土层与水文算法](modules/terrain/README.md#土层与水文)，见[流域示例](examples/planet_basin.cpp)，待统一验证。

按需分块可用 [Math 筛选与闭盒或球相交的块](modules/math/README.md#规则格网范围查询)，再用 Voxel [合并多个观察者的区块需求并判断窗口保留与安装](modules/voxel/README.md#多观察者区块需求)、[查询块的采样范围或反查受影响的块](modules/voxel/README.md#共享格点与采样范围)。[联合示例](examples/chunk_region.cpp)演示如何核对八块交界的共享格点。

[战斗](modules/combat/README.md)按输入快照计算混合伤害、穿透、护盾、治疗、格挡、招架、破防和削韧，并给出本步有效攻击时段。[贡献资格](modules/combat/README.md#贡献资格)按生命代次、截止时刻与距离过滤。弹匣开火与装填会修改传入的弹匣状态。用[调参预览](examples/README.md#战斗调参和回放)比较窗口与消耗，用[双目标回放](examples/combat_sequence.cpp)验证多段命中和打断。

[动作](modules/action/README.md)支持多组互斥、标签准入、取消窗口、优先级打断、时间线、限时输入缓存和快照回退。游戏负责应用动画、位移和业务效果。

## 构建与测试

需要 CMake 3.20+、支持 C++20 的编译器和对应的构建工具。在仓库根目录运行以下命令。

```sh
cmake -P build.cmake
```

[脚本](build.cmake)默认构建全部模块。首次编译后复用 `build/gt/`，只编译有变化的文件及受影响的依赖。每次运行 CTest，通过后原地更新本平台唯一的全量 Release 包。Windows x64 使用 `out/Win64/Release`，Linux 使用 `out/Linux/Release`。构建和测试失败时保留原包。

日常构建无需 Python。其他验证按需运行。

| 目的 | 命令 |
| --- | --- |
| 只测建造和结构破坏 | `cmake "-DONLY=Building,Destruction" -P build.cmake` |
| 用 Debug 验证 | `cmake -DCONFIG=Debug -P build.cmake` |
| 加跑[安装包示例](examples/README.md) | `cmake -DEXAMPLES=ON -P build.cmake` |
| 加跑示例、[独立对照和计时](tests/verification/README.md)（需 Python 3） | `cmake -DEXAMPLES=ON -DVERIFY=ON -P build.cmake` |
| 验证增量编译、参数切换、失败保护和同目录重装 | `cmake -P tests/build_regression.cmake` |

`ONLY`、关闭部分模块或使用非 Release 配置时只做临时验证，不更新正式包。示例和对照使用本次编译的临时安装包，也必须通过才会更新正式包。可在 `-P` 前加 `-DCMAKE_TOOLCHAIN_FILE=绝对路径` 指定工具链。

MSVC 默认代码页无法正确读取部分 UTF-8 公开头时，外部工程需指定 `/utf-8`。[安装包验证](tests/verification/README.md#运行)列出复测命令和适用范围。

切换模块时沿用同一份缓存。更换工具链、生成器、编译参数或构建配置时，脚本会在原目录重建缓存。临时安装包和独立回归目录 `build/gt-test/` 用完即清理。两个入口共用 `build/.gametools.lock` 防止同时运行。请勿在脚本管理的目录中存放手写文件。脚本不创建版本备份，也不清理其他构建目录。

## 按需接入

`ONLY` 接受逗号分隔的组件名。也可以逐项传 `-DGAMETOOLS_BUILD_<大写组件名>=OFF`，两种方式请分开使用。各模块开关默认开启，至少保留一项。需要长期链接某个模块时，可直接使用全量包中对应的 CMake 目标或静态库。聚合库 `GameTools` 包含全部已启用模块的目标文件，与模块库复用同一份编译结果。

安装时将实际写入的头文件和静态库路径及其 SHA-256 记录在 `lib/cmake/GameTools/installed.sha256`。同目录重装时，只清理记录中已不再使用且内容未变的文件。首次从无清单的旧版升级时，保留无法确认归属的旧文件。

| CMake 目标 | 静态库名（不含平台前后缀） | 用途 |
| --- | --- | --- |
| `GameTools::Inventory` | `GameToolsInventory` | 仅背包 |
| `GameTools::Math` | `GameToolsMath` | 仅空间数学 |
| `GameTools::Planet` | `GameToolsPlanet` | 球面几何、分区、坡度、选点与汇流 |
| `GameTools::Terrain` | `GameToolsTerrain` | 地貌、密度、土层搬运、河槽与地形湿度 |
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
| [空间数学](modules/math/README.md) | 向量、旋转、空间几何与弹簧 | 对数螺线、四元数与正交旋转、包围盒与接触、规则格网查询、静态空间索引和临界阻尼拉力已实现 |
| [背包](modules/inventory/README.md) | 堆栈转移、批量增减、拆合堆、整理和缩容搬迁 | 已实现 |
| [合成与生产](modules/crafting/README.md) | 配方用量、工单快照、完工、返料和领取 | 已实现 |
| [属性](modules/attributes/README.md) | 合并固定值与基点修正，限幅 | 已实现 |
| [装备](modules/equipment/README.md) | 检查冲突槽位并列出卸装实例 | 已实现 |
| [战斗](modules/combat/README.md) | 命中、混合伤害与护盾、治疗、防御反应、攻击有效段、周期效果、弹匣与换弹、拉弓与松弦 | 已实现 |
| [资源](modules/resource/README.md) | 有限采集与耗尽刷新 | 已实现 |
| [技能](modules/skill/README.md) | 学习与释放条件、成本和等待时间 | 已实现 |
| [任务](modules/quest/README.md) | 接单、累计、达标和交单 | 已实现 |
| [经济与交易](modules/economy/README.md) | 钱包收支、整单报价、费用与双边结算 | 已实现 |
| [掉落](modules/loot/README.md) | 权重总和与整数票号选择 | 已实现 |
| [动作](modules/action/README.md) | 组间互斥、优先级打断、时间线、输入缓存、快照回退、连招与蓄力 | 已实现 |
| [建造](modules/building/README.md) | 单件与批量施工计划 | 已实现选料与拼接、整组预占、接头配对与容量检查、刚体放置与姿态去重、端面与拖建投影、替换、拆除、拖建阵列和层级组合编辑 |
| [结构破坏](modules/destruction/README.md) | 耐久、支撑和脱落分组 | 无向连通索引、有向衰减、整数分载和超载迭代。有向图复用与单接口分支对照已通过 [D7 回归](modules/destruction/tests/solver_test.cpp) |
| [体素](modules/voxel/README.md) | 分块、需求合并、局部编辑与连通性 | 批量差量、六面连通、球柱选格与受损格映射。材料盒与体素格互转、整盒清除已通过 [V6 回归](modules/voxel/tests/boxes_test.cpp) |
| [星球](modules/planet/README.md) | 球面坐标、地表分区、坡度、选点与汇流 | 短弧与球壳范围、局部基准、切平面、邻接与插值、坡度与最陡下降边、顶点面积、单出口汇流、加权顺序与间距检查已实现 |
| [地貌](modules/terrain/README.md) | 地表起伏与三维实体 | 空间折线最近点、平滑衰减、球壳密度、笔刷范围与挖填已实现，见[跨块密度测试](modules/terrain/tests/field_test.cpp) |

## 模块约定

- 每个模块包含 `include/`、`src/`、`tests/` 和一份说明。公开头文件按 `gametools/<模块名>/` 组织，测试由根目录 [tests](tests/CMakeLists.txt) 注册。
- 跨模块空间数据统一使用 [空间数学约定](modules/math/README.md)。右手系，+X 向右、+Y 向上、−Z 向前，长度、时间和角度分别用米、秒和弧度。引擎坐标、单位与手性转换留在调用方。
- 对外明确输入范围、单位、结果、错误和状态归属。高频路径优先直接调用与只读视图，避免隐式分配、复制和全局状态。
- 只提取有实际复用价值的计算。保留引擎现有的物理、动画、调度与同步能力，不为兼容性再封装一套引擎。
- 新增模块时，在[模块清单](cmake/Modules.cmake)中用 `gametools_module` 登记模块名和源文件，并补齐测试。源文件路径相对于该模块的 `src/` 目录。各模块可独立验证，具体游戏的数值、资源和部署策略留在调用方。

## 研究资料

[文档索引](docs/README.md) · [Aftershock](docs/aftershock.md) · [专用服务器](docs/Dedicated-Server.md) · [Luanti](docs/Luanti.md)

`docs/` 保留原始研究与历史方案。涉及旧版 `common/`、`core/`、`gameplay/` 的相对链接可从[历史快照](https://github.com/wangshushadow-boop/GameTools/tree/e9ad5147cc79f51015d2231e0059bfc65b44fe41/docs)阅读。
