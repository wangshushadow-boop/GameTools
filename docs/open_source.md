# 开源项目选型与参考

[框架设计](framework.md) · [架构导读](README.md) · [项目复用原则](../README.md#开源复用) · [物品与流转](../gameplay/economy/README.md)

2026-12-14 初选，2026-12-15 对照六篇导读和 `GameTools-OpenSource.html` 复核。已核对重点项目的资料，未逐项验证全部版本、许可证和平台兼容性，尚未下载依赖、编译或压测。正式引入时按实际版本检查代码、数据、工具和传递依赖。

## 从选型表到项目依赖

HTML 中的 56 个项目共 117 条能力记录，分别标为源码拷贝 37 条、原库集成 37 条、借鉴设计 39 条和独立服务 4 条。下表按 GameTools 的实际用途重新分组。列在一起的候选通常只需选择一个，也可以全部跳过。

**按调用方选用的模块引入依赖。** 容器规则无需网络或存储。需要真实传输、持久化或批量计算时，分别选择满足目标平台和[公开接口约定](framework.md#模块对外承诺什么)的实现。第三方能独立解决的问题优先复用。

| 需求 | 选型表中的候选 | GameTools 的决定与验证条件 |
| --- | --- | --- |
| 行为测试 | [doctest](https://github.com/doctest/doctest)、GoogleTest | 首选 doctest 验证数值、拒绝与重试。已有测试框架则沿用。需要复杂替身时再比较 GoogleTest |
| 文件配置 | [nlohmann/json](https://json.nlohmann.me/integration/)、[yaml-cpp](https://github.com/jbeder/yaml-cpp)、toml++、TinyXML-2 | 首次读文件时选一种。沿用当前 YAML 示例优先试 yaml-cpp，若内容工具输出 JSON 则优先试 nlohmann/json。解析树止于解码边界 |
| 批量实体与调度 | Flecs、EnTT、Taskflow | 优先按下文做对照。只有独立任务确实值得并行时才评估 Taskflow，不为同一个世界叠加三套调度 |
| 状态、决策与脚本 | HFSM2、BehaviorTree.CPP、Lua、sol2 | 先用简单状态转换。层级、行为树或脚本分别按实际内容选择。脚本返回动作请求，写入仍由游戏裁决 |
| 存档 | SQLite、SQLiteCpp、cereal | 单份存档先验证恢复。需要事务或条件查询时优先试 SQLite。封装层与对象归档按需选，存档版本由项目控制 |
| 协议与压缩 | Protobuf、FlatBuffers、LZ4、Zstandard | 跨语言消息与大批只读数据分别比较，先记录实际包大小、解析和复制开销。没有带宽或空间压力时跳过压缩 |
| 数学、物理与导航 | GLM、Box2D、Jolt Physics、Recast Navigation | 引擎可用时优先复用。独立服务端按二维、三维和地图类型选所需能力。碰撞体、场景句柄不传给 Gameplay |
| 异步与文件变化 | Asio、libuv、efsw | 接入已有事件循环。收到变化只产生候选版本，校验与发布仍由项目控制。网络超时不使用暂停中的游戏时钟 |
| 网络与在线服务 | GameNetworkingSockets、ENet、libdatachannel、Nakama | 原生客户端先比较前两者，浏览器互通另评估数据通道。只有在线服务需求明确时再部署 Nakama |
| 调试与诊断 | {fmt}、spdlog、Dear ImGui、ImPlot、Tracy、magic_enum | 先用结构化结果定位拒绝原因。按需接入日志、调试面板或耗时采样。枚举名不能代替稳定的存档键 |
| 平台与资源 | SDL 3、raylib、miniaudio、stb_image、meshoptimizer | 归引擎接入、离线导入或独立示例。无画面服务器和基础规则测试无需链接 |
| 架构与游戏侧候选 | Cataclysm-DDA、OpenRCT2、Widelands、Mindustry、GGPO、OpenRA、OpenTTD、DDNet、Luanti、TrinityCore、Godot、Bevy、O3DE、Wesnoth | 完整游戏和引擎不作为 公共模块的默认依赖。[Luanti](luanti-integration.md)可以在游戏仓库单独验证。Godot、Bevy、O3DE、Wesnoth 的输入映射、依赖更新、字段编辑和剧情事件留到对应需求出现时 |

## 源码与依赖怎样进入仓库

HTML 的分类是候选用法。即便标注为“源码拷贝”，也需要结合目标版本、文件许可和依赖关系重新判断。下列目录与构建目标均为建议，尚未建包。

| 优先顺序 | 适用情形 | 交付与维护 |
| --- | --- | --- |
| 1. 直接链接 | 上游已有可独立构建的库，平台和行为符合需求 | 优先用包管理器或 CMake 目标。允许从本地已安装包构建。使用 [FetchContent](https://cmake.org/cmake/help/latest/module/FetchContent.html) 时固定提交或压缩包校验值 |
| 2. 原样收录 | 需要离线构建，或上游提供单头、合并源码 | 例如 [SQLite 官方合并版](https://www.sqlite.org/amalgamation.html)。按版本放在 `third_party/<name>/`，保留上游原件、许可和说明。单独构建，关闭该后端时无需下载或链接 |
| 3. 摘取独立实现 | 只需要小范围功能，依赖可列清，能够脱离原项目测试 | 记录原文件、依赖文件、版权与改动，保留可复现补丁和上游测试。若仍需模拟原引擎、脚本系统或全局注册表，回到整库或其他候选 |
| 4. 自行实现差异 | 上游只能解决部分需求，或引入成本高于维护通用规则 | 限于必要行为，例如会话换绑、状态可见范围、提交与回包的时序。优先复用传输、存储和压缩算法 |

**最小记录**　每个选用的组件记录上游 URL、版本和校验值、文件清单、直接和传递许可、分发材料、启用方式、目标平台、补丁及验证命令。升级时先用干净上游版本重放补丁，再跑禁用构建、启用构建、协议与旧存档兼容、故障恢复和性能对照。失败时保留上一版和可恢复的数据副本。

### 按模块选择实现

| 能力 | 首选验证 | 选择或停止的依据 |
| --- | --- | --- |
| 网络传输 | 原生双端可控时试 [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets)，需要轻量可靠 UDP 时对照 [ENet](https://github.com/lsalzman/enet) | 先让真实目标客户端完成握手、收发和重连。两端都用 UDP 不代表协议互通。引擎已有匹配协议时直接接入，避免同时维护两套连接 |
| 序列化 | 有跨语言客户端时优先试 [Protobuf](https://github.com/protocolbuffers/protobuf) | 用新旧消息与同一批快照验证兼容性和耗时，只有解码复制构成瓶颈时再对照 FlatBuffers |
| 存储 | 单进程先用 SQLite 合并版 | 检查事务中断、唯一结果、写等待和重启时间。多人同时在线并不直接要求分布式存储 |
| 诊断与测试 | doctest 运行无引擎测试，按需加入 spdlog、Tracy | 先能定位模块、输入与结果。业务可附加世界或请求信息。关闭采样后再计量发布性能 |
| 世界与模拟 | 使用现有宿主的容器和时钟，按负载试 Flecs、Taskflow 或 [Luanti 路线](luanti-integration.md) | 三者分别解决实体组织、并行任务、体素引擎需求。逐项依据[性能与兼容性基线](framework.md#性能与兼容性验证)验证 |

### 哪些能力值得带进设计

| 参考 | 借鉴点 | 落地用例 |
| --- | --- | --- |
| [Cataclysm-DDA 的数据继承](https://docs.cataclysmdda.org/JSON/JSON_INHERITANCE.html) | 区分继承、覆盖和集合修改 | [配置](../core/data/config/README.md)先采用明确的覆盖语义，来源要能追溯到定义和字段。需要列表增删时再扩展 |
| [OpenRCT2 的操作执行](https://github.com/OpenRCT2/OpenRCT2/blob/develop/src/openrct2/actions/GameActionRunner.cpp)与[同格竞争](OpenTTD.md#两家公司同时铺轨) | 对同一个操作分别考虑检查与实际执行 | 放置预览可显示费用，正式操作必须重新读取地块与库存 |
| [Widelands 的需求与运输](https://github.com/widelands/widelands/blob/1cbe8aa45b3b3e5626b36257944184aad6af5da5/src/economy/request.cc)与[OpenTTD 的货运结算](OpenTTD.md#收入与中转结算) | 拆开需求、实际转移和最终收益 | 预留不增加库存，发货转成在途，抵达后才计入目标仓。中转不能提前重复结算 |
| [Mindustry 的电力网络](https://github.com/Anuken/Mindustry/blob/19a0f40d44514f4802a8b79770456e7e32e34da0/core/src/mindustry/world/blocks/power/PowerGraph.java) | 区分网络供能与单机生产进度 | 停电时游戏传入零工作量。只有线路断开影响局部机器时才需要连通网络 |
| [GGPO](https://github.com/pond3r/ggpo)与[DDNet 的校正](DDNet.md#客户端预测与校正) | 比较整局回滚和局部重演的状态范围 | 小型确定性对战可试整局回滚。大世界优先局部预测，库存交易和奖励不参与重演 |

### 阅读源码时先对齐版本

同名项目在选型表和导读中可能对应不同提交。表中列出两份材料记录的提交前缀。复现源码路径时跟随对应文档的固定链接，比较机制时保留版本差异，不推断两个版本逐行一致。

| 项目 | HTML 的提交前缀 | 仓库导读的提交前缀 |
| --- | --- | --- |
| [TrinityCore](TrinityCore.md) | `41e42a9a5a` | `41e42a9a5a` |
| [Luanti](Luanti.md) | `d4692a50d0` | `b9f2853b39` |
| [DDNet](DDNet.md) | `0e7ca0de30` | `ff1e4dbd35` |
| [OpenTTD](OpenTTD.md) | `14ec60f248` | `2630900f33` |

## 选型结论

针对已拉取的两个源码版本，参见[源码复用指南](third_party/README.md)。其中列出可核对的调用链、上游测试、依赖范围和停止移植的条件。以下发布页与在线资料保留为选型背景。

| 项目 | 建议 | 优先验证的场景 |
| --- | --- | --- |
| [Flecs](#flecs) | 首个可选 ECS 后端候选 | 同一批作物或区域对象用普通数据和 ECS 各跑一次 |
| [EnTT](#其他可选后端) | 只需组件存储时的备选 | 引擎已有调度，需要轻量注册表 |
| [TrinityCore](#trinitycore) | 参考服务端领域模型，独立实现项目规则 | 生物模板与放置记录、物品与背包位置、有限库存 |
| [Luanti 核心](luanti-integration.md) | 游戏仓库可验证整套体素引擎，工具库先复用设计 | 区块卸载、迟到确认、跨玩家访问与持久恢复 |
| [Minetest Game、OpenRA、Expresso](#物品与生产的参考项目) | 参考玩法边界与失败用例 | 满仓、返还物、工单暂停与退料、网格容器 |
| [SQLite、Recast、GameNetworkingSockets、Nakama](#其他可选后端) | 分别评估本地存储、导航、传输和外部服务 | 需要具体能力时单独验证，不作为统一安装包 |

## Flecs

[Flecs](https://github.com/SanderMertens/flecs) 提供 C/C++ ECS。此次使用 [v4.2.0 发布页](https://github.com/SanderMertens/flecs/releases/tag/v4.2.0)和[该版本的 MIT 许可](https://raw.githubusercontent.com/SanderMertens/flecs/v4.2.0/LICENSE)作为参考。官方文档分别说明了[预制体与实例覆盖](https://www.flecs.dev/flecs/PrefabsManual.html)、[关系](https://www.flecs.dev/flecs/Relationships.html)及[系统的手动执行与流水线调度](https://www.flecs.dev/flecs/Systems.html)。

**建议接在 [Core / ECS](../core/runtime/ecs/README.md) 后面。** 先验证区域对象、批量作物或策略单位，不把物品定义、配方和每份木材都变成实体。普通对象调用 Gameplay 的路径继续保留。

| 边界 | 建议接法 | 需要防止的问题 |
| --- | --- | --- |
| 世界与标识 | 宿主持有独立世界和持久标识到运行实体的映射，销毁时解除映射 | 拿旧实体句柄操作新对象，存档绑定特定后端 |
| 模板与实例 | 由 Core 配置解析继承、引用和版本。适配层可把已解析定义映射为预制体。可变位置、生命和生长进度按实例持有 | 同时维护两套模板覆盖顺序，改一株作物影响整片田 |
| 关系与位置 | 可用关系查询地块归属或队伍。背包位置仍由容器维护，查询索引从已提交状态生成 | 两个模块分别写同一事实 |
| 推进与调度 | 宿主手动调用系统，或按阶段交给 Flecs 流水线。每个任务只安排一处 | 同一步计两次冷却、重复产出 |
| 变化与通知 | [Flecs 查询变化检测](https://www.flecs.dev/flecs/Queries.html)按表追踪组件变化，可用来跳过没有变化的批次。具体对象的变更与收件人由已确认的操作和同步规则决定 | 把表变化误当作每个实例都变化，或把组件观察回调当作成交凭据 |
| 构建 | 将 [Flecs 构建配置](https://www.flecs.dev/flecs/BuildingFlecs.html)限制在可选目标内，未启用时基础模块不需要其头文件 | 小型项目被迫引入整套运行环境 |

### 如何决定是否采用

1. 使用相同的只读定义、地图、随机种子和 600 步输入，分别用普通对象与 Flecs 更新 1,000 和 10,000 个对象。数量是测试样本，不代表容量承诺。
2. 对比各对象最终状态、完成的工单、已发奖励和销毁后旧标识行为。重载一个区域，验证另一区域和持久库存不受影响。
3. 在相同机器与优化级别记录构建时间、每步耗时中位数和第 95 百分位、内存峰值、批量增删开销。分别测试稳定遍历和频繁增删。
4. 只有行为一致且批量查询、关系表达或维护成本确有收益时才采用。若只需要轻量注册表，再对照 EnTT。无需同时维护两套后端。

## TrinityCore

[creature_template](https://trinitycore.info/database/335/world/creature_template) 属于 3.3.5a 数据库文档。调研对应 [3.3.5 分支](https://github.com/TrinityCore/TrinityCore/tree/3.3.5)，避免混用其他分支的字段。该分支的 [COPYING](https://raw.githubusercontent.com/TrinityCore/TrinityCore/3.3.5/COPYING) 收录 GNU GPL v2。它的服务端和数据结构包含特定游戏的地图、角色与协议约定。建议参考职责拆分，自行定义接口、数据和内容，暂不引入整套服务器、复制源码或导入其数据库。

| 上游资料 | 观察到的设计 | 在 GameTools 中如何应用 |
| --- | --- | --- |
| [creature_template](https://trinitycore.info/database/335/world/creature_template) 与 [creature](https://trinitycore.info/database/335/world/creature) | 模板和带位置、刷新信息的放置记录分开，放置记录引用模板 | 共享定义、场景放置、运行状态分开。怪物、农作物和生产建筑都可沿用这种分工 |
| [item_template](https://trinitycore.info/database/335/world/item_template) | `stackable` 约束每格数量，`maxcount` 约束玩家持有量 | [物品](../gameplay/economy/item/README.md)只给出可共享规则，容器检查格子，跨仓库上限由游戏检查 |
| [item_instance](https://trinitycore.info/database/335/characters/item_instance) 与 [character_inventory](https://trinitycore.info/database/335/characters/character_inventory) | 实例带独立标识与模板引用，库存记录描述包、槽位和物品的关系 | 独立实例跨背包和装备保持身份。普通材料只在需要时区分批次 |
| [npc_vendor](https://trinitycore.info/database/335/world/npc_vendor) | 商人条目包含限量和补货参数 | [交易](../gameplay/economy/trade/README.md)分开处理商品定义、商店库存和一次报价。商人的剩余量不写回共享物品定义 |

### 从生物模板推到农场建筑

| 数据层次 | 冰狼 | 锯木厂 |
| --- | --- | --- |
| 共享定义 | `ice_wolf`，移速 6.5、命中时减速 | `sawmill`，允许木板配方、标准耗时 5 秒 |
| 地图记录 | 放置点 W12，区域 A，刷新条件 | 建筑 S8，农场 F3，地块坐标与朝向 |
| 运行状态 | 本次生成的生命值、位置与追踪目标 | 当前工单、已做工作量、待领取产物 |

放置点可以先后生成多只冰狼，放置点标识不能用来判断同一次掉落是否已领。建筑重新加载时应恢复同一工单。是否持久化每项运行状态由游戏确定。没有必要把所有场景都塞进一张通用模板表。

## 物品与生产的参考项目

| 资料与许可线索 | 可借鉴的行为 | 本库的取舍 |
| --- | --- | --- |
| Luanti 的[库存 API](https://api.luanti.org/class-reference/)、[配方定义](https://api.luanti.org/definition-tables/)及[项目许可](https://github.com/luanti-org/luanti) | 容量检查、添加后返回剩余堆叠、制作后返还材料 | 区分整批交换与部分拾取，空罐等返还物参与容量检查 |
| Minetest Game 的[熔炉逻辑](https://github.com/luanti-org/minetest_game/blob/master/mods/default/furnace.lua)与[源码及媒体许可](https://github.com/luanti-org/minetest_game/blob/master/LICENSE.txt) | 工作推进、燃料、产物空间分别判断 | 测试停机与满仓。GameTools 示例采用已完成工单保留全部产物，领取失败不重抽 |
| [OpenRA](https://github.com/OpenRA/OpenRA) 的[生产队列源码](https://github.com/OpenRA/OpenRA/blob/bleed/OpenRA.Mods.Common/Traits/Player/ProductionQueue.cs) | 队列限制、暂停、取消及按已付成本退款。仓库标示 GPL-3.0 | 记录实际消耗与取消依据，验证暂停、取消、重复退款。无需移植其 C# 引擎 |
| [Expresso Inventory System](https://github.com/expressobits/inventory-system) 的[功能说明](https://expressobits.com/inventory-system/getting_started/introduction.html) | MIT，面向 Godot 4 的 C++ 插件，含网格、合成与界面分离 | 若选 Godot，可试接编辑器或展示层。先验证能否只读展示已提交库存，避免插件与 Gameplay 各维护一份可写库存 |

## 其他可选后端

| 候选与资料 | 适用位置 | 最小验证与停止条件 |
| --- | --- | --- |
| [EnTT](https://github.com/skypjack/entt)，MIT，C++ 头文件库 | 可单独选用实体注册表 | 主循环已有调度时测试组件查询。若普通对象已满足需要，跳过 ECS |
| SQLite 的[事务](https://www.sqlite.org/transactional.html)、[并发边界](https://www.sqlite.org/whentouse.html)和[发布声明](https://www.sqlite.org/copyright.html) | 单机存档、工单和领取结果。上游交付的核心代码为公有领域 | 模拟提交前中断、提交后未回包，恢复后只发一次。单个数据库文件同一时刻只有一个写入者，多服共享写入需另评估 |
| [Recast / Detour](https://github.com/recastnavigation/recastnavigation)，Zlib | 大世界的分块导航网格和路径查询 | 先测区域边界、卸载与动态障碍。引擎已有适用导航或只需棋盘图时跳过 |
| [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets)，BSD-3-Clause | `Core / transport` 的消息传输候选，支持可靠与不可靠消息 | 先验证断线、重连和消息顺序。业务去重、快照与可见范围留在上层，已有传输时无需重复接入 |
| [Nakama](https://github.com/heroiclabs/nakama)，Apache-2.0，见[权威对局文档](https://heroiclabs.com/docs/nakama/concepts/multiplayer/authoritative/) | 对战需要匹配、排行榜或账户时评估独立服务 | 若 C++ 宿主已裁决对局，只对接匹配与战果。不要在两处同时推进同一局。无在线服务需求时跳过 |

### 接入前留下哪些记录

在使用方模块记录选用原因、精确版本或提交、来源、许可与分发材料、目标平台、依赖范围和可替换路径。把通过与失败用例和测量环境附在同一处。上表中未固定版本的链接用于调研，不能代替实际发布版本的核对。
