# TrinityCore 架构与源码导读

[文档目录](README.md) · [专用游戏服务器通用设计](Dedicated-Server.md) · [上游仓库](https://github.com/TrinityCore/TrinityCore) · [本文源码快照](https://github.com/TrinityCore/TrinityCore/tree/41e42a9a5ad63d17bcae82ed60138f0354720aa6)

**一支队伍进入副本，完成两场首领战后全部离线。地图实例已经从内存中销毁。第二天队员再登录，服务器怎样找到他们原来的进度？为什么已经解锁的机关仍可使用，而昨天打到一半的战斗却重新开始？**

要回答这几个问题，需要同时理解账号、会话、地图、实体、脚本和存储。TrinityCore 将这些寿命不同的状态放在同一个持续运行的世界里，又允许一部分对象随时加载和卸载。这是理解它的主线。

> **阅读范围**　以 [3.3.5 分支的提交 `41e42a9a5a`](https://github.com/TrinityCore/TrinityCore/commit/41e42a9a5ad63d17bcae82ed60138f0354720aa6) 为准。文中路径和源码链接固定到该提交，`master` 仅用来辨别分支。本文依据源码静态分析，流程图省略部分错误分支与协议细节。标为“设计解读”和“推演”的内容是对实现意图与取舍的分析。没有把示例数字当成实测性能。

## 阅读路线

| 你想搞懂什么 | 建议先读 |
| --- | --- |
| 为什么需要这样的框架，它和普通对局服务器差在哪里 | [设计初衷](#设计初衷) · [整体架构](#整体架构) |
| 下载源码后从哪里开始，目录怎么分工 | [目录结构](#目录结构) · [进程启动与数据装配](#进程启动与数据装配) |
| 一个账号如何变成世界里的一个人 | [登录与角色入场](#登录与角色入场) · [网络消息如何分派](#网络消息如何分派) |
| 世界如何推进，地图如何并行 | [世界循环与线程模型](#世界循环与线程模型) · [地图与空间分区](#地图与空间分区) |
| 一个怪物如何出现，玩家如何看到它 | [对象模型与生命周期](#对象模型与生命周期) · [可见性与状态同步](#可见性与状态同步) |
| 移动、技能、效果和 AI 如何串在一起 | [移动与寻路](#移动与寻路) · [一次治疗如何生效](#一次治疗如何生效) · [脚本与人工智能](#脚本与人工智能) |
| 为什么副本能记住进度 | [副本选择与恢复](#副本选择与恢复) · [魔枢副本案例](#魔枢副本案例) |
| 如何避免角色和物品状态互相矛盾 | [任务与交易](#任务与交易) · [数据库与持久化](#数据库与持久化) |
| 哪些能借鉴，如何在源码中验证 | [性能与故障定位](#性能与故障定位) · [架构取舍](#架构取舍) · [源码阅读实验](#源码阅读实验) |

## 设计初衷

### 先分清框架的定位

[上游 README](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/README.md) 将 TrinityCore 定义为以 C++ 为主的 MMORPG 框架，源自 MaNGOS。它实现了特定游戏版本的服务端协议、持续世界、角色成长、任务、物品、首领事件和大量内容规则。读源码时要同时看到两层价值。地图更新、会话分派和异步查询是通用工程问题，具体数据表、消息编号、技能效果和副本规则则带有很强的游戏背景。

上一篇讨论的是“如何让独立进程为一局游戏裁决结果”。持续世界需要再回答一个问题，**当连接、玩家、地图和进程分别消失时，哪些事实仍然应该成立？**

| 需求 | 最直接的做法会遇到什么问题 | TrinityCore 中值得观察的结构 |
| --- | --- | --- |
| 登录后可以选择多个角色 | 把连接与角色合并，选角时就缺少合适的状态载体 | `WorldSocket`、`WorldSession` 与 `Player` 分离 |
| 同一张地图可供很多队伍同时使用 | 仅用地图编号定位对象，不同队伍会共享同一套首领状态 | `MapInstanced` 管理不同的 `InstanceMap` |
| 世界很大，玩家只接触局部区域 | 持续遍历所有出生点和生物，空区域也消耗时间 | 网格按需加载，按玩家和活跃对象访问附近单元 |
| 同一类生物可以出现很多次 | 把模板、出生位置和运行状态混在一条记录里，死亡后难以复用 | `CreatureTemplate`、出生数据、`Creature` 分层 |
| 有些行为是通用规则，有些只出现在一场战斗 | 所有特例都进入公共逻辑后，规则之间相互干扰 | 通用系统、SmartAI 数据与专用 C++ 脚本并存 |
| 玩家下线后进度要保留 | 保存整个进程内存会连同连接、指针、过期任务一起保存 | 保存角色事实、实例绑定和副本进度，加载时重新构造对象 |

**设计解读**　通用对局服往往可以在比赛结束后销毁整个房间。MMORPG 服务端需要在长期运行的进程中持续创建和销毁大量短命对象。划清状态归属，决定哪些信息能恢复、哪些必须重算，比先选择网络库更重要。

### 为什么先选定分支

| 阅读对象 | 入口 | 读源码时的注意点 |
| --- | --- | --- |
| [3.3.5 构建清单](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/CMakeLists.txt) | `authserver`、`worldserver` | 下文使用本分支的登录、DBC 数据、消息和对象更新路径 |
| [master 构建清单](https://github.com/TrinityCore/TrinityCore/blob/dff358b1430c0225afba090f00f6d0979416740a/src/server/CMakeLists.txt) | `bnetserver`、`worldserver`，另有 `proto` | 认证服务、协议与数据结构有差异，不能把下面的函数名、字段和顺序直接套过去 |

这篇文章沿着具体函数读设计。若你在另一个版本中找不到同名入口，先对应职责，再找那个版本的实现。

## 整体架构

### 部署视角

```mermaid
flowchart TD
    C["游戏客户端"] -->|"登录、查询服务器列表"| A["authserver"]
    A --> L[("账号库 auth")]
    C -->|"选择 Realm 后建立游戏连接"| W["worldserver"]
    W --> L
    W --> D[("内容库 world")]
    W --> P[("角色库 characters")]
    F["DBC、地形、碰撞与导航数据"] --> W
    S["通用逻辑与内容脚本"] --> W
```

这里的 **Realm** 是玩家选择的逻辑服务器。`authserver` 提供认证和服务器列表。客户端选定目标后直接与相应 `worldserver` 建立游戏连接。战斗、移动、背包等实时消息由世界进程处理。账号库提供两边都需要的账号、会话及服务器信息。

三个库表示职责划分，可以部署在同一数据库服务中。三个名字也不是三个独立的业务微服务。绝大多数实时系统在 `worldserver` 进程内通过 C++ 对象相互调用。

按顺序阅读[认证进程](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/authserver/Main.cpp#L177) · [Realm 列表](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/authserver/Server/AuthSession.cpp#L721) · [世界进程的三个数据库连接](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L652)。

### 进程内部视角

下图实线表示消息、调用或状态变化，虚线表示脚本扩展与异步结果。图中的模块并不各占一个线程。

```mermaid
flowchart TD
    Net["WorldSocket"] -->|"普通游戏包入队"| Ses["WorldSession"]
    World["World"] -->|"世界阶段"| Ses
    World --> MM["MapManager"]
    MM --> Map["Map 或 InstanceMap"]
    Map -->|"地图阶段"| Ses
    Ses --> Handler["消息处理函数"]
    Handler --> Obj["Player、Creature、GameObject"]
    Map -->|"更新活跃对象"| Obj
    Obj --> Rules["技能、任务、物品与 AI"]
    Rules -.-> Hooks["ScriptMgr 与实例脚本"]
    Obj -->|"字段变化"| Sync["按观察者组装更新"]
    Sync --> Net
    Ses --> DB["数据库工作队列"]
    DB -.->|"查询结果"| Ses
```

读图时可以沿两条路径反向追踪。

- **主动请求**从连接进入。收到施法消息后，查消息表、找到会话处理函数、构造一次技能执行，再进入规则系统。
- **时间驱动**从世界循环进入。即使玩家没有按键，生物 AI、光环周期、重生计时和副本脚本仍可能更新。只给网络收包函数打断点会漏掉这些变化。

### 谁拥有哪份状态

| 运行时对象 | 负责管理什么 | 寿命边界 | 常见误解 |
| --- | --- | --- | --- |
| `World` | 世界级配置、会话集合、全局更新和周期任务 | 服务进程运行期间 | 它不会亲自遍历所有怪物来执行 AI |
| `WorldSocket` | 一个世界连接的字节收发与连接状态 | 连接建立至关闭 | 断开连接与完成角色保存是两个时点 |
| `WorldSession` | 账号上下文、消息队列、角色关联、异步查询回调 | 登录、选角、入场到会话清理 | 选角时会话存在，角色可以为空 |
| `Player` | 一个在线角色的位姿、属性、任务、物品和社交关联 | 角色加载至从世界移除 | 同一账号可对应多个持久角色记录 |
| `Map` | 场景中的对象、网格、空间查询和更新列表 | 地图加载至卸载 | 地图编号不一定唯一确定运行实例 |
| `InstanceScript` | 某个活跃副本的遭遇进度、机关和对象引用 | 随该地图实例创建和销毁 | 脚本对象消失后，部分进度仍可从存档恢复 |
| `InstanceSave` | 实例编号、难度、重置时间及绑定关系等 | 由实例存档管理逻辑维护 | 它不是整个地图内存的副本 |

## 目录结构

以下按源码阅读需要列出关键目录。点击文件名可跳到固定提交。`game/` 以下的相对路径都以 `src/server/game/` 为基准。

### 工程顶层与服务进程

| 目录 | 作用 | 推荐入口 |
| --- | --- | --- |
| `src/` | 通过构建选项选择公共库、服务端和离线工具 | [CMakeLists.txt](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/CMakeLists.txt) |
| `src/common/` | 公共工具、计时、调度和碰撞等底层能力 | [EventMap.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/common/Utilities/EventMap.cpp) · [MapTree.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/common/Collision/Maps/MapTree.cpp) |
| `src/server/` | 组合数据库、共享模块、游戏逻辑、脚本及两个服务进程 | [构建清单](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/CMakeLists.txt) |
| `src/server/authserver/` | 登录服务入口，维护 Realm 列表和认证会话 | [Main.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/authserver/Main.cpp) · [AuthSession.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/authserver/Server/AuthSession.cpp) |
| `src/server/worldserver/` | 进程启动、监听、世界主循环、退出清理和配置样例 | [Main.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp) · [worldserver.conf.dist](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist) |
| `src/server/shared/` | 服务端共享的数据与基础设施 | [RealmList.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/shared/Realm/RealmList.cpp) |
| `src/server/database/` | 数据库连接池、事务、查询回调与各库的预处理语句 | [DatabaseWorkerPool.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp) |
| `src/server/game/` | 在线世界和通用玩法的主要实现 | [构建清单](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/CMakeLists.txt) |
| `src/server/scripts/` | 具体地区、副本、首领、技能等内容逻辑 | [脚本构建](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/CMakeLists.txt#L101) · [技能脚本示例](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Spells/spell_priest.cpp) |
| `src/tools/` | 生成地图、静态碰撞和导航等运行时所需的数据 | [工具清单](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/tools/CMakeLists.txt) |
| `sql/` | 数据库结构、基础数据与分版本的更新脚本 | [SQL 目录](https://github.com/TrinityCore/TrinityCore/tree/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql) |

### 游戏逻辑目录

| 相对路径 | 解决的问题 | 从哪里读 |
| --- | --- | --- |
| `World/` | 全服定时任务、会话与地图协调 | [World.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2357) |
| `Server/` | 世界连接、会话状态、查询结果和消息分派 | [WorldSocket.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L297) · [WorldSession.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L277) |
| `Server/Protocol/`、`Server/Packets/` | 绑定消息编号与处理函数，定义具体报文 | [Opcodes.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp) · [移动报文](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Packets/MovementPackets.cpp) |
| `Handlers/` | 将玩家的协议请求转成业务调用 | [角色](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp) · [移动](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/MovementHandler.cpp) · [技能](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/SpellHandler.cpp) |
| `Maps/` | 地图定位、实例化、地图任务与更新 | [MapManager.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapManager.cpp#L109) · [Map.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L762) |
| `Grids/` | 空间单元、网格状态和访问通知 | [GridDefines.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Grids/GridDefines.h#L34) · [GridNotifiers.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Grids/Notifiers/GridNotifiers.cpp#L29) |
| `Entities/` | 玩家、生物、物品、场景物件与字段更新 | [Object.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.h) · [Unit.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L440) |
| `Globals/` | 读取内容定义、定位运行中的对象 | [ObjectMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Globals/ObjectMgr.cpp) · [ObjectAccessor.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Globals/ObjectAccessor.cpp) |
| `DataStores/`、`Conditions/` | 读取客户端结构化数据，判断条件是否满足 | [DBCStores.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/DataStores/DBCStores.cpp) · [ConditionMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Conditions/ConditionMgr.cpp) |
| `Movement/` | 移动行为、路径查询、样条轨迹 | [MotionMaster.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/MotionMaster.cpp) · [PathGenerator.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/PathGenerator.cpp) |
| `Combat/` | 交战关系与仇恨选择 | [CombatManager.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Combat/CombatManager.cpp) · [ThreatManager.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Combat/ThreatManager.cpp) |
| `Spells/`、`Spells/Auras/` | 技能定义、一次施放、效果与持续状态 | [Spell.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3103) · [SpellAuras.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuras.cpp#L783) |
| `AI/` | 选择 AI 实现，驱动事件和行为 | [CreatureAISelector.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/CreatureAISelector.cpp#L81) · [SmartScript.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScript.cpp) |
| `Scripting/` | C++ 脚本注册、查找与回调入口 | [ScriptMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Scripting/ScriptMgr.cpp#L1033) |
| `Instances/` | 管理实例存档、绑定和遭遇状态 | [InstanceSaveMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceSaveMgr.cpp) · [InstanceScript.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L340) |
| `Groups/`、`Battlegrounds/` | 队伍、团队、战场的管理与生命周期 | [Group.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Groups/Group.cpp) · [BattlegroundMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Battlegrounds/BattlegroundMgr.cpp) |
| `Loot/`、`Mails/` | 掉落生成与持久邮件 | [LootMgr.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Loot/LootMgr.cpp) · [Mail.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Mails/Mail.cpp) |

一个实用的找代码方法是从动词开始。想知道“接受任务”时，先找 `Handlers/QuestHandler.cpp` 的接收函数，再看 `Player` 上的前提检查和状态变化，最后查角色库的保存语句。只在名为“任务”的目录里搜索，容易漏掉入口和持久化两端。

## 进程启动与数据装配

### 两个入口分别启动什么

`authserver` 在[入口函数](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/authserver/Main.cpp#L177)打开登录库、初始化 Realm 列表并启动认证网络。`worldserver` 的依赖更多。下表按 [Main.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L268) 中影响可用性的关键步骤排列。

| 阶段 | 入口 | 为什么要在此时做 |
| --- | --- | --- |
| 建立执行环境 | [I/O 线程池](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L268) | 让后续定时器、网络与异步操作具备运行环境 |
| 准备数据库 | [StartDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L652) | 分别配置登录、角色和世界内容连接，加载失败时不继续开放世界 |
| 准备 Realm | [标记离线与载入 Realm 信息](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L293) | 初始化尚未完成的世界不应提前成为可正常进入的目标 |
| 装配游戏内容 | [注册脚本加载器、调用世界初始化](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L313) | 后续系统需要有效模板、规则、脚本和地图配置 |
| 开放世界网络 | [启动 WorldSocketMgr](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L352) | 确认能监听后再更新 Realm 的在线标记 |
| 持续推进 | [进入 WorldUpdateLoop](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L411) | 世界线程开始处理会话、地图与周期工作 |
| 停机与清理 | [网络清理回调](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L373) · [退出路径](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L411) | 处理离场、会话清理、停止监听并更新 Realm 状态，避免留下失效的在线标记 |

注意阅读局部对象的析构动作。比如网络初始化后注册的清理函数出现在源文件较前面，却在对象释放时执行。沿着行号从上往下阅读时，应区分“登记清理动作”和“立即执行清理”。

### 内容为什么有加载顺序

[World::SetInitialWorldSettings](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1599) 是理解全局依赖的关键。它把文件数据、数据库内容和编译好的逻辑组装成可运行的世界。下面列的是部分依赖，省略了中间大量初始化步骤。

| 先准备 | 后使用 | 如果前者缺失 |
| --- | --- | --- |
| [DBC 数据](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1665) | [构建技能定义](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1691) | 无法从基础记录生成有效的技能描述 |
| [生物模板](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1820) | [出生数据](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1847) | 出生点引用的生物类型无法解析 |
| 生物、物品、场景物件模板 | [任务定义](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L1892) | 任务目标或奖励引用难以正确校验 |
| [注册脚本](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2123) | [加载 SmartAI 数据](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2130) | 需要先弄清哪些实现由 C++ 提供、哪些由数据库配置驱动 |
| 地图更新配置和基础定义 | [初始化地图管理器](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2194) | 无法按配置建立地图调度环境 |
| 消息处理函数 | [初始化 Opcode 表](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2210) | 连接建立后无法按消息类型定位处理逻辑 |

同一套服务端需要多种地图数据。**地形数据**回答地面高度、液体等问题。**VMap** 提供静态场景碰撞与视线信息。**MMap** 供路径查询使用。对象在地图哪个网格由运行时空间索引管理。地面有高度、两点能互相看见、角色能走到目标，是三个不同的判断。

**设计解读**　初始化函数集中展示了模块依赖，也增加了测试一个小功能的成本。调查启动报错时，优先追溯第一条无效定义或引用，后续同一批对象缺失通常只是连带现象。

## 登录与角色入场

### 一次登录至少跨越三种身份

1. **账号**允许进入某个 Realm，关联权限、角色列表与排队策略。
2. **世界会话**承载当前连接的账号状态、接收队列和异步操作。选角界面已有会话。
3. **在线角色**是在目标地图中恢复出来的实体。数据库有角色记录，不能据此断定该角色当前可以移动。

```mermaid
sequenceDiagram
    participant C as 客户端
    participant A as authserver
    participant S as 世界连接与会话
    participant D as 角色数据库
    participant M as 地图与角色
    C->>A: 登录并查询 Realm
    A-->>C: 返回可用服务器
    C->>S: 连接目标 worldserver
    S->>S: 建立会话、加载权限、加入会话队列
    C->>S: 请求角色列表
    S->>D: 异步查询该账号的角色
    D-->>S: 角色列表
    S-->>C: 发送可选角色
    C->>S: 选择角色 GUID
    S->>D: 集合查询角色及附属记录
    D-->>S: LoginQueryHolder 结果
    S->>M: 恢复 Player 并确定目标地图
    M-->>C: 入图前初始化信息
    S->>M: AddPlayerToMap
    M-->>C: 入图后初始状态
```

### 逐层追踪源码

| 步骤 | 文件与函数 | 重点观察 |
| --- | --- | --- |
| 1 | [WorldSocket::HandleAuthSessionCallback](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L452) · [权限回调](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L624) | 权限加载完成后才调用 `sWorld->AddSession`，排队决策需要知道账号权限 |
| 2 | [World::AddSession](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L329) · [World::UpdateSessions](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L3108) | 前者把请求放入队列，后者在世界更新阶段接纳会话，集中处理已有会话和排队状态 |
| 3 | [HandleCharEnumOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L254) | 发起异步角色列表查询，先返回主循环，稍后处理结果 |
| 4 | [HandlePlayerLoginOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L686) | 拦截重复加载，核对选中的角色，准备一组查询 |
| 5 | [LoginQueryHolder::Initialize](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L71) | 将角色基本信息和附属信息组织在同一个查询持有者里，方便恢复逻辑统一消费 |
| 6 | [HandlePlayerLogin](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L720) · [Player::LoadFromDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L16885) | 构造角色、恢复状态并核对归属。失败路径需解除临时对象与会话的关联 |
| 7 | [初始数据及加入地图](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L796) | 观察 `SendInitialPacketsBeforeAddToMap`、`AddPlayerToMap`、`SendInitialPacketsAfterAddToMap` 的顺序，以及失败时的位置回退 |
| 8 | [OnPlayerLogin](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L997) | 让脚本在角色登录流程的相应节点得到通知 |

**为什么加载要分阶段？** 客户端在理解附近对象之前需要知道自己是谁、在哪张地图。服务端要等角色具备有效的地图和位置才能把它放入空间索引。组装好了 `Player` 并不表示它已进入可见世界。排查“能选角色但进不了游戏”时，应分别确认查询回调、角色恢复和地图接纳。

## 网络消息如何分派

### 网络连接和玩法处理之间有一条队列

[WorldSocket::ReadDataHandler](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L297) 对部分连接级消息单独处理。普通游戏消息在确认会话和处理表条目后进入 [WorldSession 的接收队列](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L377)。业务函数通常在更新阶段被调用。

分派要回答两个问题。**Status** 约束消息在什么会话状态下合法。**ProcessingPlace** 约束在哪个更新环境里取出消息。满足其中一个并不够。

| 消息样本 | 所需状态 | 处理位置标签 | 在本分支中的含义 |
| --- | --- | --- | --- |
| [CMSG_CHAR_ENUM](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L186) | `STATUS_AUTHED` | `PROCESS_THREADUNSAFE` | 已认证即可列出角色，由世界阶段处理 |
| [CMSG_PLAYER_LOGIN](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L192) | `STATUS_AUTHED` | `PROCESS_THREADUNSAFE` | 还没有入图角色，登录流程从世界阶段开始 |
| [MSG_MOVE_HEARTBEAT](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L369) | `STATUS_LOGGEDIN` | `PROCESS_THREADSAFE` | 角色在世界中时，可由所属地图的会话更新取出 |
| [CMSG_CAST_SPELL](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L433) | `STATUS_LOGGEDIN` | `PROCESS_THREADSAFE` | 施法依赖地图中的目标与角色状态 |
| [CMSG_QUESTGIVER_ACCEPT_QUEST](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L524) | `STATUS_LOGGEDIN` | `PROCESS_INPLACE` | 两个过滤器均允许取出，仍受会话状态约束 |
| [CMSG_LOGOUT_REQUEST](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L206) | `STATUS_LOGGEDIN` | `PROCESS_THREADUNSAFE` | 离场涉及跨系统清理，由世界阶段负责 |

### 为什么同一个会话会被更新两次

[WorldSessionFilter 与 MapSessionFilter](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L71) 决定同一条队列中的哪些消息可在当前阶段被取出。下面按过滤器判断归纳，不代表最终一定调用业务函数。

| 消息标签和角色状态 | 世界阶段 | 地图阶段 |
| --- | --- | --- |
| `PROCESS_THREADUNSAFE` | 允许 | 拒绝 |
| `PROCESS_THREADSAFE`，玩家已入图 | 留给地图 | 允许 |
| `PROCESS_THREADSAFE`，无玩家或玩家未入图 | 可以取出，再由状态逻辑处理 | 拒绝 |
| `PROCESS_INPLACE` | 允许 | 允许，已被先前阶段消费的包不会再取一次 |

```mermaid
flowchart TD
    Q["普通消息进入会话队列"] --> W["World::UpdateSessions"]
    W --> WF["WorldSessionFilter"]
    WF --> S["检查会话状态与消息约束"]
    W -->|"到达地图更新时间"| M["Map::Update"]
    M --> MF["MapSessionFilter"]
    MF --> S
    S -->|"可执行"| H["调用对应处理函数"]
    S -->|"暂时不能执行"| R["按状态重新排队或忽略"]
```

`PROCESS_THREADSAFE` 表示该处理器适合规定的地图更新环境。它没有承诺函数可以从任意线程同时操作同一对象。`PROCESS_INPLACE` 也不能仅凭名字推断为在 Socket 读取回调中直接执行。判断执行位置要把**消息表、入队路径、过滤器和状态分支**放在一起看。

[WorldSession::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L277) 还设置单次调用的包处理预算，声明的限制常量为 100。注意[循环尾部](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L426)先递增再用大于号判断，因此普通路径可处理到第 101 个包。这个数字不能直接当作每秒限额。某些玩家尚未就绪的消息会被重新排队，其他状态不符的消息会被忽略。查询结果在 [ProcessQueryCallbacks](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L450) 一带被消费，退出处理则受世界阶段的条件限制。

## 世界循环与线程模型

### 一个世界循环里有多个节奏

[WorldUpdateLoop](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L495) 记录上次和本次的时间差 `diff`。不足最小间隔时等待，再重新读取时间。达到条件后把**实际经过的毫秒数**传给 `World::Update(diff)`。地图管理器还有自己的时间累积器。

```mermaid
flowchart TD
    L["WorldUpdateLoop 计算 diff"] --> Gate{"达到最小间隔？"}
    Gate -->|"否"| Sleep["等待剩余时间"]
    Sleep --> L
    Gate -->|"是"| W["World::Update"]
    W --> Sessions["世界级会话处理"]
    Sessions --> Due{"地图计时器到期？"}
    Due -->|"否"| Other["其余全服系统继续更新"]
    Due -->|"是"| Maps["按累计时间推进地图"]
    Maps --> Barrier["等待已提交的地图任务完成"]
    Barrier --> Late["DelayedUpdate"]
    Late --> Other
    Other --> L
```

[World::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2357) 还驱动拍卖、战场、队伍、匹配、世界事件、实例存档和脚本回调。不同系统有自己的计时条件，上图突出与玩家操作最相关的路径。

| 配置样例 | 快照中的取值 | 应该怎样理解 |
| --- | --- | --- |
| [MinWorldUpdateTime](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L342) | 1 毫秒 | 世界更新的最小间隔，不能据此断言稳定运行在 1,000 Hz |
| [MapUpdateInterval](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L349) | 10 毫秒 | 地图计时器的更新门槛，受配置下限与实际工作量影响 |
| [MapUpdate.Threads](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L480) | 1 | 地图更新工作线程数。初始化时大于零才启用对应执行器 |
| [Network.Threads](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L3001) | 1 | 世界网络后端使用的线程配置，与地图线程分开 |
| [ThreadPool](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L174) | 2 | 进程公共 I/O 上下文的线程池配置，不能用来推断地图并行度 |

**推演**　假设有效地图间隔为 10 毫秒，连续三次传入 3、4、6 毫秒。前两次累计 7 毫秒，第三次达到 13 毫秒。按 [MapManager::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapManager.cpp#L218) 的实现，本轮地图收到累计的 13 毫秒，之后计时器清零。如果下一次直接传入 38 毫秒，地图管理器在这次调用中发起一轮 38 毫秒的更新。这里没有按 10 毫秒拆成三轮再保留 8 毫秒的循环。

这个差异影响行为计时和过载分析。遇到长帧时，要继续看每个计时器怎样处理较大的 `diff`。某个系统只检查一次到期，另一个系统可能循环取出多个到期事件。两者即使配置相同，卡顿后的表现也可能不同。

### 地图是重要的并行边界

1. [MapManager::Initialize](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapManager.cpp#L48) 根据配置选择工作线程或直接执行。
2. 地图到期后，管理器遍历基础地图，启用工作线程时通过 [MapUpdater::schedule_update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapUpdater.cpp#L80) 递增未完成计数并把任务放入队列。
3. [MapInstanced::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapInstanced.cpp#L50) 还可以把所属副本实例分别提交给同一个更新器。因此同一地图编号下也可能存在不同的更新任务。
4. [MapUpdater::wait](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapUpdater.cpp#L70) 等待未完成任务数归零。工作线程执行完成后通过 `update_finished` 更新计数并唤醒等待方。
5. 管理器进入延迟阶段。[Map::DelayedUpdate](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L3523) 处理跨地图技能回调、运输对象、待移除对象及网格清理等工作。

**推演**　如果两张地图分别耗时 2 毫秒和 18 毫秒，即使有两个空闲工作线程可以同时开始，等待完成的时间仍至少受 18 毫秒那张地图限制。再增加几个空闲线程无法自动拆开这张地图内部的单个长任务。观察平均 CPU 之前，先找每轮最后完成的地图和实例。

### 一张地图内部做什么

沿着 [Map::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L762) 阅读，下面是同一次调用里的关键顺序。

| 顺序 | 实际工作 | 为什么值得注意 |
| --- | --- | --- |
| 1 | 更新动态空间结构，遍历已入图玩家并调用地图阶段的会话更新 | 玩家操作可能在本轮对象更新前改变世界 |
| 2 | 检查到期重生，清除上一轮访问过的单元标记 | 已死亡对象的重生和活跃区域访问使用不同机制 |
| 3 | 更新玩家，访问其周围单元，并考虑视点和活跃非玩家对象 | 地图工作量由活跃区域及对象密度共同决定 |
| 4 | 处理运输对象，调用 [SendObjectUpdates](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L876) | 这是本轮常规对象更新的一个发送点 |
| 5 | 处理排期脚本、天气、待移动对象与位置变化通知，并调用地图更新钩子 | 在发送点之后才产生的字段变化，可能要等下一轮常规发送 |
| 6 | [InstanceMap::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L4005) 在基础地图更新完成后驱动实例脚本 | 单个生物 AI 的更新时机与整张副本脚本的更新时机不同 |

这里没有把所有变化先写到一个统一的不可变快照再一次发布。不同路径可以直接发送协议消息，普通对象字段也有自己的批量更新阶段。

## 地图与空间分区

### 先问“在哪一个世界”，再问“离谁有多远”

| 概念 | 用途 | 举例 |
| --- | --- | --- |
| `MapId` | 标识地图定义 | 魔枢的地图编号是 576 |
| `InstanceId` | 区分同一地图的运行副本 | A 队的 576 号地图实例 101，B 队的实例 102 |
| `Grid` | 组织区域数据的加载、驻留与卸载 | 玩家靠近时加载该区域的出生对象 |
| `Cell` | 在更小的范围内遍历对象 | 查找周围 NPC 或访问本轮需要更新的单元 |
| 区域、分区与阶段 | 表达游戏规则、任务、位置和相位等逻辑条件 | 相同坐标的玩家可能因所在副本或可见条件不同而看不见对方 |

示例中的实例号用于说明隔离。即使甲乙拥有相同坐标，也要先确认是否在相同地图实例中，再判断距离和可见性。

[GridDefines.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Grids/GridDefines.h#L34) 规定每轴 64 个 Grid，每个 Grid 每轴 8 个 Cell。因而一个 Grid 有 64 个 Cell，整张地图每轴 512 个 Cell。Grid 边长约为 533.33 个游戏坐标单位，Cell 边长约 66.67。这里的数字描述逻辑坐标切分，不代表一次性分配了所有运行对象，也不应直接套用为其他游戏的米制尺度。

### 玩家移动时，服务器如何控制工作量

```mermaid
flowchart TD
    A["玩家进入或靠近区域"] --> B["确认所在地图与目标网格"]
    B --> C{"网格对象数据已加载？"}
    C -->|"否"| D["加载出生数据并创建对象"]
    C -->|"是"| E["复用已加载对象"]
    D --> F["访问活跃对象附近的 Cell"]
    E --> F
    F --> G{"本轮已访问？"}
    G -->|"是"| H["跳过重复单元"]
    G -->|"否"| I["标记并遍历对象"]
    I --> J["对象更新及后续可见性处理"]
```

- **加载。** [Map::EnsureGridLoaded](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L533) 先保证网格存在，再检查对象数据是否已装载，必要时交给 `ObjectGridLoader`。创建网格容器和加载内部对象是两个步骤。
- **更新。** [VisitNearbyCellsOf](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L718) 计算附近单元范围，跳过已经标记的单元。访问使用 `SetNoCreate`，避免一次普通的更新遍历把周围尚未加载的区域全部创建出来。
- **额外活跃源。** [Map::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L805) 还会考虑远端视点、部分战斗关联对象和活跃非玩家对象。屏幕上没有玩家不等于相应对象永远不会被更新。
- **卸载。** [网格状态](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Grids/GridStates.cpp) 与 [UnloadGrid](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L1649) 管理不再需要的区域。活跃对象、卸载锁和地图类型都会影响是否允许释放。

**推演**　玩家甲与乙各自需要访问 9 个 Cell，重叠 6 个。仅考虑这两次访问，去重后遍历 12 个不同单元。玩家密集时，这能避免对同一批生物反复执行相同的地图更新。不过 100 名玩家观察同一只生物时，仍然可能需要构造和发送 100 份面向不同接收者的数据。

## 对象模型与生命周期

### 先读继承，再读组合

下图只展示最主要的继承关系，省略位置、网格和地图容器相关的其他基类。箭头指向基类。

```mermaid
classDiagram
    Object <|-- WorldObject
    Object <|-- Item
    WorldObject <|-- Unit
    WorldObject <|-- GameObject
    Unit <|-- Player
    Unit <|-- Creature
```

| 类型 | 承担的职责 | 从代码中验证 |
| --- | --- | --- |
| `Object` | 类型、标识、更新字段、变化标记以及创建和更新数据块 | [Object.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L162) |
| `WorldObject` | 地图位置、距离、可见性、对象事件与空间交互 | [继承关系](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.h#L338) · [对象事件](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L961) |
| `Unit` | 可以参与生命、资源、施法、光环、移动和交战的单位 | [Unit.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.h#L782) |
| `Player` | 会话关联、角色属性、任务、物品、组队与存档 | [Player.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.h#L901) |
| `Creature` | 生物模板、生成、AI、死亡与重生 | [Creature.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Creature/Creature.h#L70) |
| `GameObject` | 门、机关、可交互场景物件 | [GameObject.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/GameObject/GameObject.h#L85) |
| `Item` | 背包中的物品实例，具有字段、拥有者和保存状态 | [Item.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Item/Item.h#L61) |

为什么背包中的物品和场景中的宝箱走不同分支？宝箱要出现在某张地图上，参与距离、可见性和交互判定。背包中的物品需要表达数量、归属和所在容器，可以没有自己的世界坐标。两者都需要标识与字段更新，因此共享较低层的 `Object` 能力。

这套实现主要通过类型继承复用基础能力，再通过 AI、移动控制器、光环和脚本对象组合行为。它和将所有游戏数据放入独立组件池、由系统批量查询的 ECS 设计有明显区别。

### 一只生物到底有几个编号

| 信息 | 生命周期 | 应该保存什么 |
| --- | --- | --- |
| 模板 `entry` | 内容定义 | 生物类型、基础数据、可选 AI 与脚本 |
| 出生记录 `spawnId` | 地图内容 | 哪个静态出生点、初始位置、刷新条件。临时召唤对象未必有静态出生记录 |
| 运行标识 `ObjectGuid` | 运行时寻址 | 在对应上下文中定位对象。解析规则取决于对象类型 |
| 地图与实例 | 对象所属场景 | 同一份出生定义在哪一个运行世界中展开 |
| 当前内存对象 | 从创建到移除 | 当前生命、目标、临时效果与事件队列 |

[Creature::LoadFromDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Creature/Creature.cpp#L1601) 和 [InitEntry](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Creature/Creature.cpp#L441) 展示出生数据和类型定义如何参与对象创建。随后对象加入地图、被附近玩家发现、按活跃范围更新，最终可能死亡、移除或随网格卸载。

**实用规则**　跨时间保存“稍后要操作哪个对象”时，先确定需要的是模板、出生点还是这一次具体运行实例。副本脚本常存 GUID，再经当前地图重新查找。查不到时要允许对象尚未创建或已经卸载。只存一个模板编号无法区分同类的两只生物。

## 可见性与状态同步

### 生成候选、判定可见、决定字段

对同一个对象，服务器要回答三个层次的问题。

1. **它可能在附近吗？** 网格和 Cell 遍历缩小候选范围。
2. **此玩家应该拥有该对象的客户端表示吗？** [WorldObject::CanSeeOrDetect](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L1548) 结合对象条件、距离、阶段和检测规则等做进一步判断。
3. **这个接收者应该知道哪些字段？** [Unit::BuildValuesUpdate](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L13547) 根据自身、拥有者、团队等关系选择可见标志。

[Player::HaveAtClient](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L22069) 与 [UpdateVisibilityOf](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L22173) 维护服务端认为某位观察者已经拥有的对象。`m_clientGUIDs` 是核心记录之一，代码还会处理自身等特殊对象。

| 之前在客户端集合里 | 现在可见 | 典型操作 |
| --- | --- | --- |
| 否 | 否 | 不需要发送 |
| 否 | 是 | 创建对象，附带所需初始字段和额外可见信息 |
| 是 | 是 | 在发生变化时更新相应字段或发送专用消息 |
| 是 | 否 | 从观察者的客户端移除对象，或加入超出范围的更新列表 |

“玩家乙不再看见某只狼”和“这只狼已经从地图上销毁”是两个独立事实。前者只改变乙的视图，其他玩家仍可继续与它交互。

### 一次生命值变化如何发给观察者

```mermaid
sequenceDiagram
    participant U as Unit
    participant O as Object
    participant M as Map
    participant V as 按玩家分组的更新数据
    participant C as 接收者
    U->>O: SetUInt32Value 写生命值字段
    O->>O: 值变化后设置变化位
    O->>M: 必要时登记为待更新对象
    M->>O: SendObjectUpdates 遍历待更新对象
    O->>V: BuildUpdate 按观察者生成字段
    O->>O: 清理本轮变化标记
    M->>V: BuildPacket 汇总各玩家数据
    M-->>C: 按玩家发送对象更新
```

| 必看的源码 | 读到这里应该能解释什么 |
| --- | --- |
| [Unit::SetHealth](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L9338) | 如何限制生命值，并触发对象字段和队伍状态的相关标志 |
| [Object::SetUInt32Value](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L577) | 为什么相同值重复写入不会重复标记该字段 |
| [WorldObject::BuildUpdate](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L3558) | 为什么遍历的是附近观察者，何时清除变化掩码 |
| [Map::SendObjectUpdates](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L3008) | 为什么第一层遍历变化对象，最后一层却按玩家发包 |
| [UpdateData::BuildPacket](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Updates/UpdateData.cpp#L94) | 如何组装对象更新块和移出范围的对象信息 |

例如一个单位的生命值在两次常规字段发送之间从 40 变为 70，紧接着变为 65。假设中间没有触发其他立即发送路径，下一次字段更新可以只携带 65。但需要展示一次治疗和一次受损时，仍要依靠各自的战斗日志或事件消息。**状态告诉客户端现在是多少，事件解释刚才发生了什么。**

这里要区分两种差量。TrinityCore 这条对象更新路径追踪字段是否变化、对象是否已被观察者认识。上一篇的快照示例按客户端明确确认的历史基准计算差量。前者清理变化位的时刻，不能解释为客户端已经确认应用了整份世界快照。

## 移动与寻路

### 普通玩家移动

从 [MSG_MOVE_HEARTBEAT 的消息登记](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/Protocol/Opcodes.cpp#L369) 进入 [WorldSession::HandleMovementOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/MovementHandler.cpp#L406)。沿着常规移动路径可以看到以下分工。

| 阶段 | 源码行为 | 设计含义 |
| --- | --- | --- |
| 解析移动者 | 确认当前受控单位，检查 `MovementInfo` | 玩家当前控制的移动者可能与角色本体不同 |
| 处理状态切换 | 等待传送、特殊移动或载具状态时走对应分支 | 位置不能脱离当前运动模式解释 |
| 整理移动信息 | 调整时间，保存移动结构，构造面向周围观察者的移动更新 | 运动信息有独立于普通属性更新的消息路径 |
| 应用后续逻辑 | 常规路径调用 [UpdatePosition 并处理着地等状态](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/MovementHandler.cpp#L498) | 移动还会影响区域、姿态、效果和交互 |

**关键差异**　这里的普通玩家移动会处理客户端提供的位置与移动状态。服务器仍负责检查和世界规则，但从这条路径推不出“服务器只收到方向输入，再逐步重算完整轨迹”。研究其他实时游戏时，应先确认线上发送的究竟是意图、状态还是轨迹。

### 服务端驱动的 NPC 移动

| 层次 | 关心的问题 | 源码入口 |
| --- | --- | --- |
| AI 或脚本 | 去追谁、何时返回、任务是否结束 | [CreatureAI](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/CreatureAI.cpp) |
| MotionMaster | 当前应执行追逐、去往指定点还是其他移动行为 | [MoveChase](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/MotionMaster.cpp#L592) · [MovePoint](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/MotionMaster.cpp#L633) |
| MovementGenerator | 某一种移动行为如何初始化、更新和结束 | [PointMovementGenerator](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/MovementGenerators/PointMovementGenerator.cpp) |
| PathGenerator | 在允许寻路的情况下，如何从起点找到可通行路径 | [CalculatePath](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/PathGenerator.cpp#L56) |
| MoveSpline | 如何将一组路径点变成随时间推进的运动 | [轨迹初始化与发送](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/Spline/MoveSplineInit.cpp#L57) · [轨迹计算](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Movement/Spline/MoveSpline.cpp) |

这些能力可以分开使用。给定一条脚本路线时，不一定要重新搜索路径。得到一条可通行的路径，也不意味着 AI 已经决定移动。遇到“生物站着不动”时，先确认 AI 是否选择目标，再看移动行为有没有生效、是否算出路径、轨迹是否已经启动。

### 跨地图移动

[Player::TeleportTo](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L1539) 和 [HandleMoveWorldportAck](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/MovementHandler.cpp#L193) 展示了跨地图传送的两个关键节点。角色需要离开原有地图上下文，在目标地图确认位置和接纳条件，随后重新建立观察关系。把旧地图中的坐标直接写成新值，无法完成地图成员关系、可见集合和副本绑定的切换。

## 一次治疗如何生效

### 先分清四种对象

| 类型 | 表达什么 | 典型寿命 |
| --- | --- | --- |
| [SpellInfo](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/SpellInfo.cpp) | 某种技能的定义、效果和目标规则 | 由技能管理器维护，可被多次施放引用 |
| [Spell](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3103) | 某次施放的施法者、目标、阶段、开销和临时结果 | 从准备到完成或取消 |
| [Aura](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuras.cpp#L340) | 需要持续存在的效果及其来源、周期、时长等状态 | 可以超过原施法对象的寿命 |
| [AuraApplication](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuras.cpp#L553) 与 [AuraEffect](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuraEffects.cpp#L813) | 前者描述效果如何作用于某个目标，后者负责具体效果项及周期逻辑 | 随目标关系、效果激活与移除变化 |

一次直接治疗可能根本不需要创建持续光环。范围光环则可能同时作用于多个目标，需要区分效果的拥有者和每个目标上的应用关系。由此也能解释为什么施法者结束读条后，持续治疗仍能继续。

### 玩家施法与 NPC 施法在哪里汇合

```mermaid
flowchart TD
    P["玩家请求 CMSG_CAST_SPELL"] --> H["HandleCastSpellOpcode"]
    H --> Check["核对技能定义、可用性与目标参数"]
    N["NPC 或脚本决定施法"] --> C["WorldObject::CastSpell"]
    Check --> S["创建 Spell，进入 prepare"]
    C --> S
    S --> V{"满足施放条件？"}
    V -->|"否"| End["结束本次施放"]
    V -->|"是"| T["立即执行或由事件继续推进"]
    T --> E["目标选择与效果分派"]
    E --> Heal["直接治疗与生命值变化"]
    E --> Aura["光环与后续周期效果"]
```

[玩家入口](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/SpellHandler.cpp#L274) 读取技能编号、技能书和目标信息，并处理某些特例。[WorldObject::CastSpell](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L2833) 供游戏逻辑主动发起施法。两者都能构造 `Spell` 并调用 `prepare`。触发标志、施法来源、原始施法者会影响检查和结算，公共执行路径允许不同调用策略。

### 顺着一次普通直接治疗往下追

假设乙当前生命值 80，上限 100，甲的直接治疗在效果修正后为 30。忽略暴击、吸收和额外脚本修正。下面的数字只用于辨别治疗量与实际恢复量。

| 步骤 | 源码位置 | 应观察的值 |
| --- | --- | --- |
| 1. 构造施法 | [HandleCastSpellOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/SpellHandler.cpp#L335) | 本次施法关联哪个玩家、目标和定义 |
| 2. 准备 | [Spell::prepare](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3103) | 绑定目标、安排 `SpellEvent`，按适用条件执行初次 `CheckCast` |
| 3. 推进 | [WorldObject::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L961) · [SpellEvent::Execute](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L7585) | 对象事件随时间执行，让读条或延迟效果跨越多次更新 |
| 4. 执行 | [Spell::_cast](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3383) | 普通路径可能再次检查，随后选择目标、处理资源和发送施放消息。条件会在准备期间变化 |
| 5. 效果 | [Spell::HandleEffects](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L5141) · [EffectHeal](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/SpellEffects.cpp#L1216) | 根据效果类型分派，治疗效果先累积数值。尚不能把 30 当作实际恢复值 |
| 6. 目标结算 | [TargetInfo::DoDamageAndTriggers](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L2585) | 构造 `HealInfo`，处理暴击等修正，调用 `HealBySpell`，使用有效治疗量参与后续逻辑 |
| 7. 应用 | [HealBySpell](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L6360) · [DealHeal](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L6104) | 处理吸收和有关回调，最终交给目标修改生命值 |
| 8. 截断 | [ModifyHealth](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L8321) · [SetHealth](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L9338) | 新生命值为 100，有效恢复为 20，多出的 10 不会变成额外生命 |
| 9. 呈现 | [治疗日志](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L6365) · [地图对象更新](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L3008) | 治疗事件和最终生命字段分别到达各自的发送路径 |

**为什么要检查两次？** 甲开始施法时乙在范围内，等到读条结束时乙可能已移动、死亡或改变状态。[准备阶段](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3177) 与 [施放阶段](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Spell.cpp#L3446) 能处理不同时间点的条件。并非所有触发技能都执行完全相同的检查。

**为什么事件顺序重要？** [Unit::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L440) 明确要求先推进对象事件，再处理当前施法槽。只看这两个调用的输入输出，看不见其生命周期依赖。调换顺序可能使已完成的技能对象滞留在引用位置。

### 持续治疗走另一条路径

[EffectApplyAura](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/SpellEffects.cpp#L1061) 处理光环效果的应用。[Aura::UpdateOwner](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuras.cpp#L783) 负责推进拥有者侧的效果状态。[AuraEffect::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuraEffects.cpp#L813) 与 [PeriodicTick](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Spells/Auras/SpellAuraEffects.cpp#L864) 负责到期后的周期行为。

排查“施放成功但持续效果没出现”时，应分别确认是否产生光环、是否创建对应目标的应用关系、周期是否推进以及是否被提前移除。只在施法请求入口观察到成功，不能推断后续每一次周期都生效。

## 脚本与人工智能

### 哪些逻辑放在哪里

| 需求 | 适合从哪里开始读 | 原因与代价 |
| --- | --- | --- |
| 改生物基础数值或出生位置 | [ObjectMgr](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Globals/ObjectMgr.cpp) 及世界内容表 | 模板或出生记录即可表达，需维护数据引用 |
| 进入某状态后说话、移动或施法 | [SmartAI](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartAI.cpp#L274) 与 [SmartScript](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScript.cpp#L231) | 常用的事件、条件、动作和目标可由记录组合，长链条较难追踪 |
| 多阶段首领、跨对象互动 | [ScriptedAI 与 BossAI](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/ScriptedAI/ScriptedCreature.cpp#L497) | 自定义状态和流程直接，增加代码和构建维护量 |
| 多个首领共同决定门或机关状态 | [InstanceScript](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L340) | 状态放在副本范围，单个首领销毁后仍可恢复 |
| 某个技能的特定行为 | [技能脚本实例](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Spells/spell_priest.cpp) | 将单个内容例外放在具体技能附近，需理解通用效果的回调时机 |
| 跨角色的登录、保存或世界更新扩展 | [ScriptMgr](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Scripting/ScriptMgr.cpp#L1929) | 公共钩子能复用，过多隐式副作用会增加阅读成本 |

此处的“脚本”含义很宽。`src/server/scripts/` 中大量逻辑是参与构建的 C++。SmartAI 则使用数据库中的事件与动作记录。两者的编辑方式、类型检查和调试方法不同。

### AI 是怎样被选中并执行的

1. [Creature::AIM_Initialize](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Creature/Creature.cpp#L1016) 为生物建立 AI 并初始化。
2. [FactorySelector::SelectAI](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/CreatureAISelector.cpp#L81) 包含宠物等特殊分支。一般情况下先尝试专用脚本 AI，随后根据配置的 `AIName` 或合适的工厂选择实现。
3. 生物位于需要更新的范围内时，[Creature::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Creature/Creature.cpp#L671) 在适当状态调用 [Unit::AIUpdateTick](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L9491)，再进入具体 AI 的 `UpdateAI(diff)`。
4. [SmartAI::UpdateAI](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartAI.cpp#L274) 会检查条件、目标和脚本更新。[SmartScript::OnUpdate](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScript.cpp#L3520) 推进定时记录，[ProcessEvent](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScript.cpp#L2767) 和 [ProcessAction](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScript.cpp#L257) 对应事件判定与动作执行。
5. 决策可以请求移动或施法。寻路、轨迹、技能效果和生命值修改继续由相应系统处理。

例如“某 NPC 生命较低时为同伴施放治疗”，应依次核对配置绑定、AI 是否被更新、条件针对谁、目标选择是否正确、是否真的进入施法流程。AI 决定施放，不保证目标最终获得治疗。

### 三种含义不同的事件

| 机制 | 谁驱动 | 典型问题 |
| --- | --- | --- |
| [对象事件队列](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L961) | `WorldObject::Update` | 某次技能执行何时继续 |
| [EventMap](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/common/Utilities/EventMap.cpp) | 拥有它的 AI 或脚本显式推进 | 某个首领下一次行动何时到期 |
| [ScriptMgr 回调](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Scripting/ScriptMgr.cpp#L1340) | 业务代码到达相应节点时调用 | 世界更新、玩家登录等事实发生后通知谁 |

若 NPC 的一个定时动作始终没有触发，先看具体 AI 在什么条件下提前返回。计时器只有在其所有者执行更新时才会向前走。仅仅登记了任务，不保证现实时间经过后就执行。

## 副本选择与恢复

### 一张地图如何产生多个互不干扰的世界

[MapManager::CreateMap](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapManager.cpp#L109) 定位地图。[MapInstanced::CreateInstanceForPlayer](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapInstanced.cpp#L116) 处理可实例化地图中的玩家归属。[InstanceMap::AddPlayerToMap](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L3888) 处理实际进入。选中实例与允许玩家入场是两个环节。

```mermaid
flowchart TD
    Entry["选择普通地下城实例"] --> Personal{"有个人永久绑定？"}
    Personal -->|"有"| Saved["按已有绑定寻找实例"]
    Personal -->|"无"| Login{"带登录恢复实例号？"}
    Login -->|"有"| Restore["寻找对应实例或从匹配存档恢复"]
    Restore -->|"无法恢复"| Fail["返回失败，由入场逻辑处理"]
    Login -->|"无"| Group{"队伍有有效绑定？"}
    Group -->|"有"| Saved
    Group -->|"无"| Other{"有个人普通绑定？"}
    Other -->|"有"| Saved
    Other -->|"无"| New["生成实例号并创建新实例"]
    Saved --> Load["复用内存实例或按存档重建"]
    Load --> Join["继续做入场和绑定检查"]
    Restore -->|"恢复成功"| Join
    New --> Join
```

图中只描述[普通副本选择分支](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapInstanced.cpp#L146)。战场另有路径，难度、永久绑定冲突、重置状态和进入条件还会影响最终结果。特别要注意，登录恢复指定实例失败时，函数可以返回空。它不会在这个分支中悄悄创建一场全新进度替代旧进度。

### 三份容易混淆的副本状态

| 对象或记录 | 关心什么 | 生命周期 |
| --- | --- | --- |
| `InstanceMap` | 正在运行的地图，里面有哪些对象、哪些玩家、哪些网格 | 活跃时在内存中，空闲后可以卸载 |
| `InstanceSave` 与玩家或队伍绑定 | 谁应回到哪一个实例，哪个难度，何时重置 | 存档管理器维护，相关记录可跨地图卸载保留 |
| `InstanceScript` 与序列化进度 | 首领是否完成、关联机关如何恢复、额外脚本数据 | 脚本对象随地图销毁，明确写入的进度可恢复 |

[InstanceSaveManager::AddInstanceSave](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceSaveMgr.cpp#L76) 管理存档对象，[InstanceSave::SaveToDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceSaveMgr.cpp#L194) 负责保存相关信息。[InstanceMap::CreateInstanceData](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L4031) 根据实例模板和脚本注册表创建脚本，恢复时读取角色库中的实例数据并调用 `Load`，新建时调用 `Create`。

**地图已卸载、实例已重置、玩家绑定已解除**是三种不同情况。地图卸载主要回收运行时资源。实例重置和绑定变化会改变以后可以进入哪一份进度。判断是否能继续副本时要分别检查它们。

## 魔枢副本案例

以下用魔枢（The Nexus，地图 576）的实际代码回答开头的问题。这个例子特别适合学习**同一个机关如何在两种加载顺序下得到一致的状态**。

### 首领死亡后，谁来解锁机关

[instance_nexus.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L26) 将该副本脚本绑定到 576 号地图，初始化保存头和首领数量。在生物和机关创建时，实例脚本记录需要再次查找的 GUID。

```mermaid
sequenceDiagram
    participant B as Anomalus 的 AI
    participant I as 魔枢实例脚本
    participant Base as InstanceScript 基类
    participant DB as 角色库工作队列
    participant G as 关联机关
    B->>I: 进入战斗，设置 IN_PROGRESS
    I->>Base: 校验并记录状态
    B->>I: 死亡，设置 DONE
    I->>Base: 请求切换到 DONE
    Base->>DB: 排队更新实例进度
    Base-->>I: 状态切换成功
    alt 机关对象已加载
        I->>G: 清除不可选择标志
    else 机关对象稍后才加载
        G->>I: OnGameObjectCreate
        I->>I: 读取对应首领状态
        I->>G: 已完成时清除不可选择标志
    end
```

| 源码 | 关键观察 |
| --- | --- |
| [boss_anomalus.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/boss_anomalus.cpp#L73) | 这个具体首领继承 `ScriptedAI`，在重置、接战、死亡回调中显式调用 `SetBossState` |
| [InstanceScript::SetBossState](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L340) | 基类检查编号、重复设置、已经完成的状态等，正常切换后请求保存并更新关联对象 |
| [魔枢的 SetBossState](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L121) | 基类接受变化后，根据首领编号查找对应机关，完成时清除 `GO_FLAG_NOT_SELECTABLE` |
| [魔枢的 OnGameObjectCreate](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L100) | 即使机关晚于首领完成事件创建，也会读取当前进度并让机关进入正确状态 |
| [同副本的另一个首领](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/boss_keristrasza.cpp#L66) | 另一个实现使用 `BossAI`，可对照 [公共重置、死亡和接战逻辑](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/ScriptedAI/ScriptedCreature.cpp#L507)，理解公共基类与手写回调的区别 |

### 为什么进行中的战斗没有原样恢复

[InstanceScript::GetSaveData](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L453) 组合保存头、首领状态与可选扩展数据。[SaveToDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L60) 把完成掩码和数据写入请求提交到角色库。恢复时，[ReadSaveDataBossStates](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Instances/InstanceScript.cpp#L437) 对读回的状态做明确转换。

| 保存的状态 | 基类恢复后的状态 | 玩家可观察到的含义 |
| --- | --- | --- |
| `NOT_STARTED` | `NOT_STARTED` | 该段遭遇尚未完成 |
| `IN_PROGRESS` | `NOT_STARTED` | 重新开始，旧战斗的临时目标和计时器不延续 |
| `FAIL` 或 `SPECIAL` | `NOT_STARTED` | 临时状态按基础恢复规则归一化 |
| `DONE` | `DONE` | 已完成事实可供重新出现的机关和其他规则查询 |

假设存档已经成功写入，实例尚未重置且队伍仍有有效绑定，第二天登录时就能找到原有实例编号，重建地图并读回已完成的进度。昨日打到一半的那一场会回到未开始。每个副本还可以读写额外的脚本数据，具体行为以派生脚本为准。

**这里最值得借鉴的是让对象既能响应变化，也能从当前事实重建。** 如果只在死亡回调里解锁机关，机关当时尚未加载就会错过消息。反过来，只在初始化时查询一次，已经加载的机关又无法实时响应。两个入口都读取同一份首领状态，正好覆盖这两种顺序。

## 任务与交易

### 接受任务与领取奖励是两个阶段

[HandleQuestgiverAcceptQuestOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/QuestHandler.cpp#L105) 处理发起者、任务来源与可接取条件。进入 [Player::AddQuestAndCheckCompletion](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L14624) 后先记录已接任务，再检查当前进度能否立即完成。对于已有足够物品的任务，玩家无需等待下一次拾取事件才能满足条件。

[HandleQuestgiverChooseRewardOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/QuestHandler.cpp#L251) 负责领取请求的检查，随后才进入 [Player::RewardQuest](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L14861)。任务目标已达成、奖励可以放入背包、实际已领取是不同事实。

| 层次 | 典型内容 | 为什么分开 |
| --- | --- | --- |
| 任务定义 | 前提、目标、可选奖励、奖励邮件 | 所有角色可以复用同一个定义 |
| 玩家进度 | 是否已接、完成计数、是否满足条件 | 同一任务对不同玩家有不同进度 |
| 领取处理 | 奖励选择、物品变化、经验、声望等 | 领取时需要重新核对角色与交互对象 |
| 附加行为 | 任务给予者的 AI、场景事件或邮件 | 允许特定内容改变通用流程之外的表现与后续行为 |

阅读包含多个系统的函数时，画出每个写入点的事务边界。例如 [任务奖励邮件](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L14961) 有自己的数据库事务。不能仅凭它和其他奖励都出现在同一个 C++ 函数里，就认定所有结果都已在一个数据库事务中提交。

### 两个玩家交换物品时，如何保存双方

[HandleAcceptTradeOpcode](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/TradeHandler.cpp#L251) 在双方确认后还要检查交易状态、物品归属、可用空间和金额等条件。特别值得读的是[成功路径最后几行](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/TradeHandler.cpp#L534)。

```mermaid
sequenceDiagram
    participant T as 交易处理函数
    participant A as 玩家甲
    participant B as 玩家乙
    participant Q as 角色库任务队列
    participant DB as 数据库
    T->>T: 确认条件并完成内存交换
    T->>T: 创建同一个角色库事务
    T->>A: 追加背包与货币保存语句
    T->>B: 追加背包与货币保存语句
    T->>Q: CommitTransaction 排队
    par 游戏逻辑继续执行
        T-->>A: 发送交易完成状态
        T-->>B: 发送交易完成状态
    and 数据库工作线程执行
        Q->>DB: 执行事务
    end
```

这里有两个不同层次的保证。

- **共同的事务边界。** 两名玩家都调用 [SaveInventoryAndGoldToDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L19323)，共用同一个事务对象。双方的背包和金额写入可以在同一数据库事务内处理，避免主动拆成两次独立保存。
- **完成通知的时机。** [CommitTransaction](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L281) 将任务入队。交易处理函数随后发出完成通知。调用方在这条路径上没有等待数据库成功回执，因此从“收到交易完成消息”不能推导出“数据库已经确认持久化”。图中的两条并行路径没有规定谁先结束。

**设计解读**　若业务要求“用户看到成功时，结果已持久提交且可在重试后查询”，可以在新设计中引入稳定业务编号、事务结果记录和提交回调。这里讨论的是额外要求，不能把它们写成这段 TrinityCore 代码已具备的保证。

## 数据库与持久化

### 三套数据按用途分开

| 数据库 | 代表性记录 | 主要使用时机 | 语句定义 |
| --- | --- | --- | --- |
| `auth` | 账号、Realm 信息、账号权限相关记录 | 登录、选择服务器、会话初始化 | [LoginDatabase](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/Implementation/LoginDatabase.cpp) |
| `world` | 生物模板、出生点、任务、掉落关系、SmartAI 内容 | 世界初始化、内容查找和管理操作 | [WorldDatabase](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/Implementation/WorldDatabase.cpp) · [ObjectMgr](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Globals/ObjectMgr.cpp) |
| `characters` | 角色、物品实例、背包位置、任务进度、邮件、实例绑定及进度 | 角色加载、定时保存、交易、离场和副本恢复 | [CharacterDatabase](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/Implementation/CharacterDatabase.cpp) |

可以用一把钥匙来理解这条边界。账号库回答“哪位用户登录了”，世界内容回答“钥匙是什么、能打开哪个机关”，角色库回答“这个具体钥匙由哪个角色持有”。在线对象还要维护“这次交互是否满足距离、状态和任务条件”。

### 从数据表反查对象关系

查看[角色库基础结构](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql)时，先找关联键。下图是业务含义上的关联，不代表所有字段都声明了数据库外键。

```mermaid
flowchart TD
    A["账号 ID"] --> C["characters.account"]
    C -->|"角色 guid"| Inv["character_inventory"]
    Inv -->|"item 对应 guid"| I["item_instance"]
    C -->|"角色 guid"| Q["character_queststatus"]
    C -->|"角色 guid"| B["character_instance"]
    B -->|"instance 对应 id"| D["instance"]
    G["group_instance"] -->|"instance 对应 id"| D
```

| 要查的事实 | 先找哪条记录 | 继续关联什么 |
| --- | --- | --- |
| 一名玩家的角色属于哪个账号 | [characters](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L1341) 中的 `guid` | 读取 `account`，不要把角色 GUID 当作账号 ID |
| 某件物品在哪个格子，堆叠了多少个 | [character_inventory](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L881) 的 `guid、bag、slot、item` | `item` 指向 [item_instance](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L2029) 的 `guid`。实例记录另有类型、拥有者和数量 |
| 某角色的任务做到哪里 | [character_queststatus](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L977) 的角色与任务组合 | 查看状态与目标计数，任务定义仍来自世界内容 |
| 角色或队伍会返回哪场副本 | [character_instance](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L855) 和 [group_instance](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L1622) | 在 [instance](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/sql/base/characters_database.sql#L1974) 查看地图、难度、重置时间、完成掩码与脚本数据 |

这些表揭示了一个常用设计。物品本身与它占用哪个容器位置分开记录，副本本身与谁绑定到副本分开记录。当角色换格子或队伍成员变化时，可以单独处理关系。代价是业务写入必须维护多份记录之间的一致性。

### 分清同步、异步和结果回调

| 调用 | 行为 | 应留意的代价 |
| --- | --- | --- |
| [Query](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L209) | 在调用路径上获取查询结果 | 阻塞时间直接影响当前执行环境。实例恢复中就能看到[同步查询](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L4049) |
| [AsyncQuery](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L245) | 交给后台执行，调用方随后处理结果 | 等结果回来时玩家、会话或目标状态可能已经变化 |
| [DelayQueryHolder](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L265) | 将一组查询及其结果组织起来 | 便于角色恢复，不等同于自动具备跨记录写事务语义 |
| [Execute](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L492) | 普通写入交给任务队列 | 需要关注队列增长与失败处理 |
| [CommitTransaction](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L281) | 组合多条写入并排队执行 | 调用返回只代表走完提交请求路径 |
| [AsyncCommitTransaction](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L304) | 通过结果任务返回可继续处理的回调对象 | 调用方需要在正确的生命周期内消费结果 |
| [DirectCommitTransaction](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L330) | 直接占用连接执行事务 | 会增加当前调用耗时，需看具体错误处理行为 |

**读异步代码时至少找两个位置。** 一个是请求在哪里提交，另一个是哪个执行上下文取得结果。例如角色查询从消息处理函数发起，而会话的 [ProcessQueryCallbacks](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L1059) 才是消费就绪结果的重要入口。只看 SQL 执行耗时无法解释玩家从点击登录到真正入图的全部等待。

### 为什么大量玩家不一定同时自动保存

[PlayerSaveInterval 样例](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/worldserver.conf.dist#L363) 是 90,000 毫秒。[角色载入代码](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L17351) 把第一次保存时间随机化到原间隔的一半至一点五倍。按此样例推演，首轮大致分布在 45 至 135 秒之间，避免重启后集中上线造成相同的写入峰值。

[Player::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L1154) 消费计时器。[SaveToDB](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L18996) 开始事务，并把后续计时器重置为配置间隔。远距离传送期间存在延迟保存分支。[保存子项](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L19290) 包括背包、任务、技能、光环、成就和声望等。角色的宠物等相关对象还可能有独立的保存调用。

要区分“样例配置文件的值”和“未提供某个配置键时的代码回退值”。例如 [World.cpp](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L719) 为 `PlayerSaveInterval` 传入的回退是 15 分钟。调试时要确认进程加载了哪份配置，不能只凭文档或一行默认参数估计当前行为。

### 退出和恢复为什么不能简化为删除对象

[WorldSession::LogoutPlayer](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L484) 涉及多个系统。在需要保存的离场路径上，可以依次看到角色保存、频道和队伍清理、脚本通知，以及从地图移除角色并解除会话关联。

- 只断开连接，可能还没有完成角色离场与持久化。
- 只删除地图中的实体，其他系统仍可能持有队伍关系、邀请或脚本引用。
- 重启后可以从持久数据重新构造角色与副本进度。原连接、未提交事务、事件队列与进行中战斗不会因此自动完整恢复。

## 性能与故障定位

### 先分辨等待发生在哪一层

[World::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2357) 有多个分段计时点。[World::UpdateSessions](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L3108) 记录会话相关耗时。[Map::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L902) 提供按地图和实例区分的对象指标。[主程序](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L297) 还登记了数据库队列相关指标。是否采集和输出取决于构建与部署配置。

| 现象 | 先看的地方 | 如何继续区分 |
| --- | --- | --- |
| 全服同时停顿 | 世界循环的 `diff`、地图调度等待、同步查询 | 看是否有一个慢地图阻塞全局等待，或世界线程本身被同步调用占用 |
| 只有某个副本卡顿 | 地图编号、实例号、活跃单元与生物数量 | 区分局部对象密度、脚本事件集中触发、寻路和观察者数量 |
| 玩家已连接但不能操作 | 会话状态、角色是否入图、消息过滤器 | 确认消息是否入队、当前阶段是否有资格消费、处理函数是否拒绝 |
| 移动流畅但血条延迟 | 直接移动消息与普通字段更新两个入口 | 分别检查移动广播、变化位、可见集合和地图发送时间 |
| 首领已完成但机关不可点 | 实例编号、`SetBossState`、机关创建钩子 | 判断是进度缺失、脚本未绑定、对象尚未加载，还是机关状态未重新应用 |
| 重启后角色数据回退 | 角色库队列、最后成功写入和重启时间 | 区分保存尚未到期、已排队未完成、数据库失败和载入了其他实例 |
| 某个 NPC 有目标却不执行行为 | AI 工厂、活跃单元、`UpdateAI`、事件和技能检查 | 区分没有被更新、走了其他 AI、条件未满足和施法被拒绝 |

建议记录的最小上下文是 Realm、地图编号、实例号、角色或对象 GUID、消息类型或技能编号、更新阶段和耗时。涉及角色或账号的标识应按诊断范围控制，避免将认证内容写入日志。

### 哪些成本会随人数放大

以一张地图为单位，可以把工作分成四组。下面是分析模型，不能直接当作上游性能数据。

| 成本 | 更直接的驱动量 | 常见误判 |
| --- | --- | --- |
| 对象模拟 | 去重后的活跃单元、活动对象数、每个对象本轮执行的工作 | 只按地图面积或总出生点估计 |
| 可见性查询 | 观察者数、附近候选数量、状态变更和视点变化 | 用网格数量直接代表网络开销 |
| 属性同步 | 发生变化的对象、每个对象的接收者、每位接收者可见的字段 | 认为同一只怪只算一次 AI，就只需要发送一次 |
| 持久化 | 同时登录和离场的数量、事务大小、数据库队列等待 | 只观察数据库平均查询耗时 |

假设 100 个角色在同一片区域内彼此可见，每人都产生一次需要通知其他人的变化，潜在的有向观察关系是 `100 × 99 = 9,900`。分成 10 个互不相见、每组 10 人的区域后，对应关系为 `10 × 10 × 9 = 900`。实际报文会合并或筛选字段，这里的 9,900 和 900 表示候选关系数。它解释了为什么相同在线人数下，集中到主城和分散到副本会有完全不同的成本。

## 架构取舍

### 与通用 Dedicated Server 参考设计对照

| 设计问题 | [通用参考设计](Dedicated-Server.md)选用的方案 | TrinityCore 3.3.5 源码展示的方案 |
| --- | --- | --- |
| 承载单元 | 房间拥有一局世界 | 长期运行的 Realm 同时维护大陆、地下城实例、战场及全服系统 |
| 时间推进 | 示例采用固定步长和有上限的补算 | 实际经过时间驱动世界，地图与子系统分别判断更新条件 |
| 操作分派 | 输入按步冻结，再统一进入规则 | 会话队列由世界和地图阶段的过滤器分别消费 |
| 玩家移动 | 客户端提交控制状态，服务端推进参考运动 | 常规移动处理客户端的移动状态和坐标，特殊移动另有路径 |
| 对象同步 | 相对已确认快照基准构造差量 | 客户端已知对象集合、更新字段变化位及专用协议消息共同工作 |
| 并行 | 房间隔离，按需引入任务池 | 地图与实例可投递至地图执行器，之后等待并做延迟更新 |
| 持久化 | 参考方案对关键资产强调可查询的提交结果 | 同步查询、异步任务、事务与回调多种模式并存，须逐条确认语义 |
| 扩展 | 通用接口与替换实现 | 对象继承、管理器、数据库配置、SmartAI、C++ 脚本钩子 |

### 建议借鉴什么

| 设计机制 | 值得保留的原因 | 采用前需要考虑的成本 |
| --- | --- | --- |
| 会话、玩家和地图分开管理 | 能自然表达选角、换图、退出等中间状态 | 合法状态组合增多，需要更明确的生命周期测试 |
| 按地图分区、按活跃单元更新 | 将遍历工作集中到玩家和活跃对象周边 | 跨边界交互、特殊视点和远距离关联需要补充规则 |
| 模板、出生记录、运行对象分开 | 大量对象可以共享内容，同时独立演化 | 标识的作用域容易混淆，需要明确查找上下文 |
| 按观察者构造字段 | 能按所有者和队伍关系传递不同信息 | 热点区域的筛选与编码成本仍需测量 |
| 先保存业务事实，再恢复实例状态 | 有助于对象卸载、重建和进度延续 | 要明确哪些临时状态应被重置，哪些必须恢复 |
| 通用执行逻辑与具体内容脚本分离 | 多个角色、技能和副本可共享执行机制 | 隐式回调、全局管理器和内容特例增加追踪成本 |

有几处不宜机械复制。大量全局访问点在单个世界进程内调用方便，但让同一进程里的多套独立环境和单元测试更难隔离。深层对象继承带来成熟的行为复用，也使拆出单个技能系统时需要同时处理许多对象依赖。地图级并行有清晰的工作边界，却没有自动解决一张超大热点地图的扩容问题。

若目标是理解**跨机器的同一连续世界**，需要另外研究区域所有权、跨区移交、分布式存储和多实例一致性。不能把本分支的地图工作线程当成已经实现的跨服务器分区系统。

## 源码阅读实验

所有链接都可直接阅读。以下是用于自行追踪的观察点和预期现象，未声称已运行对应服务端。若使用不同提交，建议按函数名定位。

| 顺序 | 观察路径 | 要回答的问题 |
| --- | --- | --- |
| 1 | [WorldUpdateLoop](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/worldserver/Main.cpp#L495) → [World::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/World/World.cpp#L2357) → [MapManager::Update](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/MapManager.cpp#L218) | 如果世界层连续调用三次，地图层是否一定更新三次？记录各次 `diff` 与地图计时器值 |
| 2 | [WorldSocket 入队](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSocket.cpp#L389) → [两个过滤器](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L71) → [处理函数调用](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Server/WorldSession.cpp#L325) | 对比登录和施法消息，标出当前角色是否存在、是否入图和所在阶段 |
| 3 | [角色加载](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/CharacterHandler.cpp#L720) → [加入地图](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L583) → [可见性判断](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Player/Player.cpp#L22173) | “角色数据正常”“地图接纳成功”“旁人已经看见”分别发生在哪里？ |
| 4 | [写生命值](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L9338) → [设置变化位](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L577) → [按玩家汇总](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Maps/Map.cpp#L3008) | 同一个字段连续写两次，观察者可能看到哪些结果？日志和最终数值为何不同？ |
| 5 | [AI 选择](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/CreatureAISelector.cpp#L81) → [AI 更新](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Unit/Unit.cpp#L9491) → [公共施法入口](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Entities/Object/Object.cpp#L2833) | 哪些判断只属于玩家消息处理，哪些效果逻辑由 AI 和玩家共同执行？ |
| 6 | [首领死亡](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/boss_anomalus.cpp#L110) → [进度变化](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L121) → [机关创建](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L100) | 按两种相反的加载次序演算，机关是否都能得到正确的可交互状态？ |
| 7 | [交易完成](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/Handlers/TradeHandler.cpp#L534) → [事务入队](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/DatabaseWorkerPool.cpp#L281) → [事务执行](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/database/Database/Transaction.cpp) | 何时修改了内存，何时提交了写请求，何时才有数据库执行结果？ |

第一遍建议只跟踪第 1、2、4 条。能说清一条消息如何进入会话、在哪个阶段执行、怎样变成其他玩家收到的数据，就已经掌握了世界进程的主要运行路径。第二遍再研究第 5、6、7 条，重点关注跨时间、跨对象和跨数据库边界的状态如何交接。

## 参考与版本

- [TrinityCore 3.3.5 源码快照](https://github.com/TrinityCore/TrinityCore/tree/41e42a9a5ad63d17bcae82ed60138f0354720aa6) 与 [分支说明](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/README.md) 是本文的主要资料。章内链接定位到相同版本的源码或配置样例。
- [master 分支的服务端构建清单](https://github.com/TrinityCore/TrinityCore/blob/dff358b1430c0225afba090f00f6d0979416740a/src/server/CMakeLists.txt) 仅用于对照入口差异。
- [TrinityCore Wiki · Smart Scripts](https://trinitycore.info/database/335/world/smart_scripts) 可配合 [SmartScriptMgr.h](https://github.com/TrinityCore/TrinityCore/blob/41e42a9a5ad63d17bcae82ed60138f0354720aa6/src/server/game/AI/SmartScripts/SmartScriptMgr.h) 阅读。遇到枚举或字段差异时以对应分支为准。
- [Dedicated Server 通用设计](Dedicated-Server.md) 给出另一套可以独立实现的参考方案。建议对照两篇的计时、同步与存储章节阅读。
