# 开源项目选型与参考

[四类游戏场景](README.md) · [项目复用原则](../README.md#开源复用) · [物品与流转](../gameplay/economy/README.md)

调研日期为 2026-12-14。下面区分上游提供的能力与 GameTools 的接入建议。本轮核对了官方文档、仓库和部分源码，尚未下载依赖、编译或压测。项目名旁的许可证是调研线索，正式引入时按实际版本检查代码、数据、工具和传递依赖。

## 选型结论

| 项目 | 建议 | 优先验证的场景 |
| --- | --- | --- |
| [Flecs](#flecs) | 首个可选 ECS 后端候选 | 同一批作物或区域对象用普通数据和 ECS 各跑一次 |
| [EnTT](#其他可选后端) | 只需组件存储时的备选 | 引擎已有调度，需要轻量注册表 |
| [TrinityCore](#trinitycore) | 参考服务端领域模型，独立实现项目规则 | 生物模板与放置记录、物品与背包位置、有限库存 |
| [Luanti、Minetest Game、OpenRA、Expresso](#物品与生产的参考项目) | 参考玩法边界与失败用例 | 满仓、返还物、工单暂停与退料、网格容器 |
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
