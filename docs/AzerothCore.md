# AzerothCore 架构设计与源码导读

**一次任务奖励为什么要绕过这么多层？** 玩家点击交任务，核心要核对任务状态、选择奖励、处理满级分支、更新角色，再把变化发给客户端。运营者只想在周末把其中一部分经验翻倍。如果为此复制整套交任务逻辑，下次核心修正奖励规则时，就要在两处追踪同一个问题。

AzerothCore 给出了一种具体做法。让核心掌握流程，在有明确业务含义的位置调用脚本，把活动规则、配置和数据放在可单独维护的模块里。理解这套设计要同时看两件事，**核心把哪些决定交给扩展，以及调用返回后核心还会做什么**。

本文沿 [azerothcore-wotlk 的固定版本](https://github.com/azerothcore/azerothcore-wotlk/tree/35e05f37195d7c674e96b9f2d7f08d726a79a794) 阅读面向《巫妖王之怒》3.3.5a 的 C++ MMORPG 服务端。设计动机和取舍是根据代码做的工程解读。文中的流程图省略无关分支，调试练习给出预期观察点。分支、模块版本和参考资料见[文末](#参考与版本)。

## 阅读路线

| 你想回答的问题 | 阅读顺序 |
| --- | --- |
| 为什么这样分工 | [设计初衷](#设计初衷) → [整体架构](#整体架构) → [目录结构](#目录结构) |
| 一个角色怎样进入世界 | [启动与关闭](#启动与关闭) → [登录与重连](#登录与重连) → [消息分派](#消息分派) |
| 服务器一直在算什么 | [世界与地图调度](#世界与地图调度) → [对象模型与生命周期](#对象模型与生命周期) → [移动与可见性](#移动与可见性) |
| 业务规则如何执行 | [一次治疗如何生效](#一次治疗如何生效) → [内容与人工智能](#内容与人工智能) → [魔枢副本案例](#魔枢副本案例) |
| 一个模块怎样参与核心逻辑 | [模块如何装配](#模块如何装配) → [钩子的调用契约](#钩子的调用契约) → [登录欢迎语](#登录欢迎语) → [周末经验奖励](#周末经验奖励) |
| 改了规则后怎样保证数据正确 | [数据库与迁移](#数据库与迁移) → [存档与交易](#存档与交易) → [故障定位与验证](#故障定位与验证) |
| 怎样迁移这套设计经验 | [与前两篇对照](#与前两篇对照) → [源码练习](#源码练习) |

第一次阅读可以先看整体架构，再直接读两个模块案例。遇到不清楚的执行时机，回到消息分派和地图调度。第二遍再从一条业务路径追到数据库。

## 设计初衷

一个长期运行的游戏世界有三种不同的变化节奏。连接随网络情况建立和消失，角色与地图状态随模拟推进，运营规则可能只在某几天生效。把这些变化放进同一个对象会怎样？玩家一断线，角色该不该立即消失？活动一结束，已经领取的奖励该不该撤回？地图卸载后，已经解开的机关又由谁记住？

| 约束 | 代码给出的分工 | 付出的代价 |
| --- | --- | --- |
| 登录、选角、进入世界有不同前提 | 连接、账号会话和角色分开，包处理器检查状态 | 许多回调必须考虑尚无角色、正在切图和正在退出 |
| 大量对象只与附近少数人有关 | 地图负责空间组织，玩家维护自己已经认识的对象 | 视点变化、相位变化和对象移除都要修正双方关系 |
| 不同队伍可以同时进入同一副本 | 地图模板复用，每个运行实例持有自己的控制状态 | 需要实例标识、绑定、存档和重置策略 |
| 大量内容共用机制，少数内容需要特殊规则 | 模板和事件表描述常规行为，C++ 脚本表达复杂时序 | 一项行为可能横跨数据库、注册代码和脚本 |
| 多个维护者希望独立发布功能 | 模块单独组织源码、配置、SQL，通过钩子接入 | 编译兼容、执行顺序、数据迁移和运行时开销仍由整服承担 |

这里的“模块”有两层含义。地图、会话和技能是按职责划分的核心子系统。放在 `modules/` 下的扩展是按交付边界组织的功能包。一个功能包可以同时订阅世界、玩家和指令事件。一次玩家事件也可能进入多个功能包。

## 整体架构

先按进程看。客户端先与登录服务联系，选择区服后与世界服务建立游戏连接。三种数据库承担不同数据职责，可以部署在同一数据库实例上。图中的箭头表示主要访问关系。

```mermaid
flowchart TD
    Client["游戏客户端"] -->|认证与区服列表| Auth["authserver"]
    Client -->|选服后的游戏连接| World["worldserver"]
    Auth --> A[("账号与区服库")]
    World --> A
    World --> C[("角色库")]
    World --> W[("世界内容库")]
    Data["地图、碰撞、导航与客户端表"] --> World
    Module["编入的模块、配置与迁移文件"] -.-> World
```

再看 `worldserver` 内部。下图按调用关系拆分，虚线表示在业务执行过程中同步调用扩展。图中每个模块无需各自启动一个网络服务。

```mermaid
flowchart TD
    Socket["WorldSocket"] --> Queue["WorldSession 收包队列"]
    World["World 世界循环"] --> SM["WorldSessionMgr"]
    World --> MM["MapMgr"]
    SM -->|世界过滤器| Queue
    MM --> Map["Map 与 InstanceMap"]
    Map -->|地图过滤器| Queue
    Queue --> Handler["操作码与处理器"]
    Handler --> Obj["Player、Unit 与具体玩法"]
    Map --> Obj
    Obj -.-> Hooks["ScriptMgr 与脚本注册表"]
    Hooks -.-> Ext["内置脚本与外部模块"]
    Obj --> Sync["对象更新与业务消息"]
    Sync --> Socket
    Obj --> Save["查询、事务与保存"]
```

### 模块间传递什么

| 发起方 | 接收方 | 传递的内容 | 接收方承担的责任 |
| --- | --- | --- | --- |
| `WorldSocket` | `WorldSession` | 已拆分的游戏包 | 等待合适的处理阶段，检查当前状态 |
| `WorldSession` | 业务处理器 | 操作码、包内字段、会话上下文 | 将客户端表达的操作解析为可验证的请求 |
| 处理器 | `Player`、`Spell` 等 | 当前角色、目标标识、技能和物品信息 | 查找实体，执行业务条件与状态变更 |
| `World` | `MapMgr` | 实际经过的时间 | 分配地图任务并等待本轮工作结束 |
| 玩法代码 | `ScriptMgr` | 具体事件、对象、可选的可修改参数 | 选出订阅者，将结果按该事件的约定交回调用方 |
| 对象与地图 | 观察者的会话 | 创建、字段变化、离开视野或专用消息 | 为不同客户端发送各自需要的信息 |
| 角色或副本 | 数据库层 | 查询集合、预处理语句、事务 | 将需要跨会话保留的事实写入相应的库 |

例如登录欢迎语只需要角色自己的会话。一次治疗还涉及目标、施法规则和观察者。交易更进一步，要同时考虑两位玩家持有的物品与金币。三条路径共享网络入口，后续责任完全不同。

## 目录结构

以下按阅读任务列出主要目录。`src/server/game/` 内部继续按业务拆分，示例链接指向能看见实际分工的文件。先从 [根构建文件](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/CMakeLists.txt)、[服务端构建入口](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/CMakeLists.txt) 和 [应用目标](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/CMakeLists.txt) 确认哪些目录会参与构建。

| 路径 | 作用 | 适合从这里查的问题 |
| --- | --- | --- |
| `src/common/` | 公共配置、日志、时间等基础能力 | [配置如何进入进程](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/common/Configuration/Config.cpp) |
| `src/server/apps/authserver/` | 登录服务入口与认证会话 | [区服列表从哪里返回](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/authserver/Server/AuthSession.cpp) |
| `src/server/apps/worldserver/` | 组装世界服务、网络、线程和生命周期 | [启动顺序](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp) 与 [默认配置说明](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/worldserver.conf.dist) |
| `src/server/database/Database/` | 连接池、查询、异步任务与事务 | [执行 SQL 时会不会阻塞调用者](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Database/DatabaseWorkerPool.cpp) |
| `src/server/database/Updater/` | 查找、比对和执行更新文件 | [模块的 SQL 从哪里来](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L159) |
| `src/server/game/` | 常驻世界、会话、对象与可复用的玩法机制 | [一次世界更新](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L1132) |
| `src/server/scripts/` | 内置地区、副本、首领和其他内容脚本 | [脚本构建](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/CMakeLists.txt) 与 [魔枢实例](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp) |
| `modules/` | 独立扩展的构建与加载入口生成 | [目录名如何变成函数名](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/modules/CMakeLists.txt#L150) |
| `src/tools/` | 构建数据提取和转换工具 | [哪些工具随构建启用](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/tools/CMakeLists.txt) |
| `data/sql/base/` | 按目标库划分的初始表结构和数据 | [基础库路径的选择](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/DBUpdater.cpp#L113) |
| `modules/<模块名>/conf/` | 模块配置模板，说明参数与默认值 | [经验活动配置](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/conf/mod-double-xp-weekend.conf.dist) |
| `modules/<模块名>/data/sql/` | 模块拥有的分库 SQL | [欢迎语及其本地化](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/data/sql/db-world/skeleton_module_acore_string.sql) |

### 游戏核心内部

下面的路径均相对 `src/server/game/`。

| 子目录 | 负责什么 | 需要一起看的协作者 |
| --- | --- | --- |
| [World/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp) | 组织初始化、世界周期和全局任务 | 会话管理、地图管理、脚本 |
| [Server/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp) 与 [Server/Protocol/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp) | 连接、会话、包队列、操作码表 | 各类包处理器 |
| [Handlers/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp) | 登录、移动、施法、任务、交易等协议入口 | 角色和各业务对象 |
| [Globals/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Globals/ObjectMgr.cpp) | 加载模板、映射和共享数据 | 数据库、生成逻辑、脚本名 |
| [Maps/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapMgr.cpp) | 地图创建、更新调度、实例生命周期 | 网格、地图任务、玩家与 NPC |
| [Grids/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Grids/GridDefines.h) 与 [Grids/Notifiers/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Grids/Notifiers/GridNotifiers.cpp) | 空间分区、邻域访问和通知 | 地图、观察者、可见性规则 |
| [Entities/Object/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Object/Object.h) | 标识、同步字段与世界对象基础行为 | [对象更新数据](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Object/Updates/UpdateData.cpp) |
| [Entities/Unit/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Unit/Unit.h)、[Player/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.h)、[Creature/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Creature/Creature.h) | 单位公共能力、玩家特有状态、生物行为 | 技能、移动、AI、角色存档 |
| [Entities/Item/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Item/Item.h) 与 [Entities/GameObject/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/GameObject/GameObject.h) | 物品实例与场景交互物 | 背包、交易、生成、机关和副本 |
| [Movement/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Movement/MotionMaster.cpp) | 移动行为切换、路径和样条 | 单位、地形、导航、客户端消息 |
| [Spells/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp) 与 [Spells/Auras/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Auras/SpellAuras.cpp) | 一次施法、效果、持续状态及其生命周期 | 单位、效果处理函数、脚本 |
| [AI/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/AI/CreatureAISelector.cpp) 与 [AI/SmartScripts/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/AI/SmartScripts/SmartAI.cpp) | 选择 AI、接收事件、执行数据驱动行为 | 生物模板、事件表、具体脚本 |
| [Instances/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp) | 实例脚本、遭遇状态和保存接口 | [实例存档管理](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceSaveMgr.cpp)、具体副本 |
| [Scripting/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgr.h) 与 [Scripting/ScriptDefines/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp) | 注册表、脚本类别、回调与返回值约定 | 核心调用点、内置脚本和扩展 |
| [Modules/](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Modules/ModuleMgr.cpp) | 保存和读取启用的模块名称 | 启动代码与构建生成的清单 |

特别留意最后一行。游戏核心内的 `Modules/` 能回答“启用了哪些名字”。要追踪“哪个函数把脚本注册进来了”，应回到仓库根目录下的 `modules/` 和 `ScriptMgr`。

## 启动与关闭

理解启动顺序的关键是区分三件事。配置文件已经读入，脚本对象已经构造，世界数据已经可用。这三个时点有先后之分。

| 顺序 | 源码位置 | 这一阶段完成什么 |
| --- | --- | --- |
| 1 | [应用配置和模块配置](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L187) | 先读取主配置和模块配置，为后续系统提供选项 |
| 2 | [绑定两个加载函数](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L274) → [ScriptMgr::Initialize](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgr.cpp#L124) | 注册基础脚本，依次调用内置脚本与模块加载器，准备钩子索引 |
| 3 | [StartDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L444) | 建立数据库加载流程，传入模块清单，允许模块参与数据库加载 |
| 4 | [SetInitialWorldSettings](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L302) | 将配置映射为运行参数，初始化标识和内容，依次建立世界所需的数据结构 |
| 5 | [加载脚本名](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L439) → [脚本数据库阶段](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L880) | 把数据层引用与已注册的脚本联系起来 |
| 6 | [地图管理器](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L937) 与 [操作码表](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L957) | 准备地图执行环境、消息与处理器的对应关系 |
| 7 | [网络启动阶段](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L365) → [OnStartup](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L400) → [WorldUpdateLoop](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L415) | 进程进入持续服务阶段 |

**为什么脚本构造函数里不适合查角色表？** [初始化脚本](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L284) 先于该入口的 `StartDB()`。构造时可以声明订阅关系，依赖数据库的工作要选数据库就绪后的回调。即使数据库可查，也要另行确认需要的模板是否加载完毕。

同理，[OnBeforeConfigLoad](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L187) 的名字很容易让人以为文件还没读。沿调用者向上走，会发现它处在世界配置处理过程中，应用级选项已经可读。这正是后面欢迎语模块刷新缓存的位置。

退出时，[主循环返回后的清理](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L420) 包括记录结束状态、触发 `OnShutdown`，并根据套接字激活配置决定是否在此处标记区服离线。角色另有退出保存路径。进程异常中止时，不能假设这些回调一定运行，所以重要进度需要在运行期间就有保存点。

## 登录与重连

有三个问题经常被统称为“登录成功”。账号是否通过认证？世界服是否接受了这一会话？选定角色是否已经在某张地图里？每个问题都对应不同的对象。

```mermaid
sequenceDiagram
    participant C as 客户端
    participant A as 登录服务
    participant S as 世界连接与会话
    participant D as 数据库
    participant M as 地图与脚本
    C->>A: 账号认证和区服查询
    A->>D: 访问账号与区服信息
    A-->>C: 返回区服列表
    C->>S: 建立世界连接并认证
    S->>D: 异步查询账号信息
    D-->>S: 认证回调
    C->>S: 选择角色
    alt 角色仍在世界中且允许接管
        S->>M: 重新关联已有角色并同步状态
    else 从数据库加载角色
        S->>D: 提交角色查询集合
        D-->>S: 完成后处理角色数据
        S->>M: 恢复角色并尝试加入地图
        M-->>S: 成功路径进入登录钩子
    end
```

1. 登录服务的 [AuthSession](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/authserver/Server/AuthSession.cpp) 与世界服的 [WorldSocket](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSocket.cpp#L604) 处理不同连接。后者异步查账号资料，完成认证后将会话交给 [WorldSessionMgr](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSocket.cpp#L814)。
2. [HandlePlayerLoginOpcode](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L720) 处理选角。留意 [已有在线角色分支](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L825) 和 [DelayQueryHolder](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L835)。后者把多项角色查询组织起来，结果就绪后进入 `HandlePlayerLoginFromDB`。
3. [LoadFromDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L850) 负责恢复并校验角色，随后还有 [加入地图与检查实例有效性](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L950)。查到角色行，只完成了其中一部分。
4. 在这条正常加载路径上，[OnPlayerLogin](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L1173) 位于靠后的位置。重连另有 [HandlePlayerLoginToCharInWorld](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L1184)。开发者要分别验证两条路径，尤其不能直接用连接次数计算每日首次登录奖励。

| 对象 | 管理的事实 | 结束或失效时要考虑什么 |
| --- | --- | --- |
| `WorldSocket` | 一条网络连接、读写缓冲 | 连接关闭后，角色是否仍留在世界里 |
| `WorldSession` | 账号上下文、收包、查询回调、当前选角 | 回调到达时，角色是否仍与原请求匹配 |
| `Player` | 角色在世界中的业务状态 | 退出、传送、死亡等情况下还能否进行原操作 |
| 角色库记录 | 能跨进程恢复的角色数据 | 内存中发生的最近一次变化是否已完成保存 |

## 消息分派

接收包与执行玩法之间有一道队列。[WorldSocket](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSocket.cpp#L526) 对走普通入队路径的包检查接收队列规模，再交给会话。部分协议控制消息有专门的处理分支。对普通游戏消息，第一处应该查的是 [Opcodes.cpp](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp)。

| 操作码 | 会话条件 | 处理标记 | 阅读重点 |
| --- | --- | --- | --- |
| [CMSG_PLAYER_LOGIN](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp#L192) | `STATUS_AUTHED` | `PROCESS_THREADUNSAFE` | 此时可以还没有世界中的角色 |
| [MSG_MOVE_HEARTBEAT](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp#L369) | `STATUS_LOGGEDIN` | `PROCESS_THREADSAFE` | 角色在世界中时可由地图阶段处理 |
| [CMSG_CAST_SPELL](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp#L433) | `STATUS_LOGGEDIN` | `PROCESS_THREADSAFE` | 施法处理器从当前地图取得单位上下文 |
| [CMSG_ACCEPT_TRADE](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp#L413) | `STATUS_LOGGEDIN` | `PROCESS_THREADUNSAFE` | 接受交易放在世界会话阶段 |

```mermaid
flowchart TD
    Q["会话队列中的普通消息"] --> P{"操作码处理标记"}
    P -->|THREADUNSAFE| W["世界会话阶段"]
    P -->|THREADSAFE| I{"角色已在世界中？"}
    P -->|INPLACE| B["两种过滤器均可通过"]
    I -->|是| M["地图会话阶段"]
    I -->|否| W
    W --> Check{"会话状态符合要求？"}
    M --> Check
    B --> Check
    Check -->|是| H["执行对应处理器"]
    Check -->|否| R["按状态分支处理异常或延后"]
```

[MapSessionFilter 与 WorldSessionFilter](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp#L68) 决定本阶段能否取这个包，[WorldSession::Update](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp#L555) 还要检查状态和本轮处理限制。过滤器允许进入某阶段，并不保证操作会成功。即使 `INPLACE` 在两种过滤器中都返回允许，队列中同一个包被取走后也不会因此执行两遍。

**对扩展的影响**　某个回调由施法触发，另一个回调由交易触发，两个回调可能在不同调度阶段访问同一份模块数据。操作码的线程标记只描述该包的处理约定，不能自动保证扩展里的全局容器可以并发写入。

## 世界与地图调度

### 世界循环如何计时

[WorldUpdateLoop](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L586) 读取 `MinWorldUpdateTime`，计算当前与上一次更新之间的实际毫秒差。间隔不足时等待并重新读时钟，达到条件后把实际 `diff` 交给 [World::Update](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L1132)。

假设最小间隔设为 10 毫秒，而上轮工作耗费 26 毫秒。忽略其他开销，下一次传入的差值约为 26 毫秒。这段循环不会自动把这次工作切成两个 10 毫秒模拟步，再保留 6 毫秒。排查定时器漂移时，先看实际差值及每个子系统怎样消费它。

### 地图为什么有两个时间参数

在 [世界会话阶段](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L1228) 之后，世界循环会走到 [地图调度](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L1255)。[MapMgr::Update](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapMgr.cpp#L251) 对地图分组。步骤 0 对普通地图做完整更新，步骤 1 对战场和竞技场做完整更新，步骤 2 对地下城类地图做完整更新。步骤 3 检查计时器，满足条件后才回到步骤 0。

| 参数 | 调度器传入什么 | 地图拿它做什么 |
| --- | --- | --- |
| `s_diff` | 本轮世界更新的时间差 | 处理地图内会话和玩家更新 |
| `t_diff` | 轮到完整更新的组取得累计时间，其他组收到 0 | 控制是否继续处理非玩家对象、成批发送对象更新等工作 |

```mermaid
flowchart TD
    W["World 更新"] --> S["世界会话过滤与处理"]
    S --> G["MapMgr 确定本轮完整更新组"]
    G --> A["为各地图传入两个时间差"]
    A --> Q["地图会话过滤与处理"]
    Q --> D{"t_diff 为零？"}
    D -->|是| L["更新玩家并处理延迟可见性"]
    D -->|否| F["更新玩家与非玩家对象"]
    F --> O["发送对象更新并处理地图脚本"]
    O --> J["等待本轮地图工作结束"]
    L --> J
    J --> T["相应组执行延迟更新并推进调度步骤"]
```

建议同时打开 [Map::Update 的前半段](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L440) 和 [完整更新分支](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L485)。短路径在会话循环内更新玩家，处理延迟可见性后提前返回。完整路径在后面的循环更新玩家并标记附近区域，再调用 `UpdateNonPlayerObjects` 和 `SendObjectUpdates`。玩家更新在两条路径里各出现一次，读代码时要把互斥条件一起看。

[InstanceMap::Update](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L2169) 还多一层判断。先更新基础地图，只有 `t_diff` 非零且存在实例脚本时，才调用实例脚本的 `Update(t_diff)`。因此不能用玩家回调次数来估算副本事件计时器走了多少次。

### 并行的边界

| 位置 | 源码行为 | 性能含义 |
| --- | --- | --- |
| [MapMgr::Initialize](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapMgr.cpp#L56) | 配置的线程数大于零时启用地图工作线程 | 未启用时走直接调用路径 |
| [MapInstanced::Update](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapInstanced.cpp#L44) | 遍历运行实例，可把子实例交给更新器 | 不同实例有机会并行推进 |
| [MapUpdater](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapUpdater.cpp#L124) 与 [等待点](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapMgr.cpp#L279) | 提交任务、跟踪未完成数量、等待完成 | 单张耗时地图可能拖住全局后续工作 |
| [延迟更新](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/MapMgr.cpp#L282) | 等待之后再按组做延迟处理 | 跨阶段排查问题时应记录任务何时完成 |

例如三个并发任务分别耗时 2、3、23 毫秒，假设工作线程充足、同时开始且没有额外依赖，等待全部完成至少要 23 毫秒。继续增加线程也无法拆开那个 23 毫秒的任务。实际排查时应分别统计任务排队、单图执行、等待和延迟处理的时间。这里的数值仅用于解释调度。

## 对象模型与生命周期

先沿继承关系理解“能做什么”，再按所属地图和会话判断“现在能做什么”。图只保留与本节相关的主继承链。

```mermaid
classDiagram
    Object <|-- WorldObject
    Object <|-- Item
    WorldObject <|-- Unit
    WorldObject <|-- GameObject
    Unit <|-- Player
    Unit <|-- Creature
    WorldSession --> Player : 当前角色
    Map --> WorldObject : 空间管理
```

| 类型 | 共有能力或特殊职责 | 设计上的直接结果 |
| --- | --- | --- |
| [Object](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Object/Object.h) | 对象标识、字段与更新数据 | 物品也可以拥有需要同步的字段 |
| `WorldObject` | 位置、地图和空间关系 | 场景机关可以参与可见性判断 |
| [Unit](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Unit/Unit.cpp) | 生命、状态、光环、移动与技能相关能力 | 玩家和生物可以走相同的底层治疗结算 |
| [Player](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp) | 会话、任务、背包、角色进度 | 玩家操作由会话解析，角色保存由玩家相关代码组织 |
| [Creature](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Creature/Creature.cpp) | 生物模板、生成、AI、重生 | 可将决策交给不同 AI，保留共有单位规则 |
| [GameObject](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/GameObject/GameObject.h) | 门、机关等世界交互对象 | 能与副本状态关联，无需带上完整单位行为 |
| [Item](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Item/Item.h) | 物品实例及持有关系 | 背包物品无需加入地图空间索引 |

### 同一个名字背后的三种身份

假设同种生物在两个副本里各有一只。**模板编号**回答它们共用哪份属性。**生成记录**回答设计上应在哪里出现。**运行时对象与所在实例**回答本次操作到底影响哪一只。召唤产生的临时对象还可能没有常驻生成记录。按模板编号保存“这只生物已经触发过事件”，很容易让另一个副本也跳过事件。

对玩家也一样。[加入地图](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L258) 和 [离开地图](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L723) 会改变其空间关系。异步回调如果只持有旧指针，即使回调发起时角色有效，也无法据此判断回调返回时角色仍属于原实例。建议保存必要的标识，回到正确执行阶段后重新查找，并再次核对地图、实例和业务前提。

## 移动与可见性

### 两种移动来源

| 路径 | 输入和主要处理 | 建议观察的细节 |
| --- | --- | --- |
| 玩家控制的常规移动 | [HandleMovementOpcodes](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/MovementHandler.cpp#L405) 接收含位置的移动信息 | 传送、当前控制对象、是否在世界中和控制状态都会影响处理 |
| 服务端驱动的点移动 | [MotionMaster](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Movement/MotionMaster.cpp) 管理移动行为，[PointMovementGenerator](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Movement/MovementGenerators/PointMovementGenerator.cpp#L79) 准备并启动样条 | 联读 [PathGenerator](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Movement/MovementGenerators/PathGenerator.cpp) 和 [MoveSplineInit](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Movement/Spline/MoveSplineInit.cpp)，区分找路径和沿路径运动 |

普通玩家移动包携带位置。处理器里可以分别找到 [向附近对象发送移动信息](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/MovementHandler.cpp#L464) 和 [更新移动者位置](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/MovementHandler.cpp#L487)。分析这套协议时，要分开讨论服务端拥有哪些裁决权、客户端上传什么、服务端实际重算什么。仅凭“服务端权威”无法推导出它采用每帧只上传按键并在服务器完整重放物理的模型。

### 进入视野和字段更新是两件事

[Player::UpdateVisibilityOf](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerUpdates.cpp#L1752) 同时看 `HaveAtClient` 和 `CanSeeOrDetect`。前者表示服务器记录中这个客户端已经知道该对象，后者判断当前是否应该可见。前者也不等于客户端已经把模型画出来。

| 过去已知 | 现在可见 | 关系变化 | 这一层的工作 |
| --- | --- | --- | --- |
| 否 | 否 | 继续不可见 | 无需创建 |
| 否 | 是 | 进入视野 | 构造创建数据，建立可见关系 |
| 是 | 是 | 继续可见 | 保留关系，字段变化由更新路径处理 |
| 是 | 否 | 离开视野 | 构造超出范围数据，解除可见关系 |

```mermaid
flowchart TD
    C["附近候选对象"] --> V{"观察者是否已知？"}
    V -->|否| New{"现在可见？"}
    V -->|是| Old{"现在仍可见？"}
    New -->|是| Create["创建对象并建立关系"]
    New -->|否| Skip["无需发送"]
    Old -->|否| Drop["通知离开并解除关系"]
    Old -->|是| Stay["保持关系"]
    Stay --> Fields["按需构造字段变化"]
    Create --> Pack["按接收者组织数据"]
    Fields --> Pack
    Drop --> Pack
```

[Map::SendObjectUpdates](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L1744) 从变化对象集合取对象，调用 `BuildUpdate`，将结果组织到按玩家区分的结构里。随后还要经过 `CanSendObjectUpdatesToPlayer`，再构包并发送。专用移动消息、施法日志和这条字段更新路径各有入口。

例如甲一直看见目标，乙刚进入视野，丙已离开。一次生命值变化对甲可能只需字段增量，对乙需要建立初始状态，对丙则要先确认可见关系已经解除。测带宽时应分别记录创建量、移除量、稳定可见时的增量和专用消息量。只统计地图玩家总数解释不了频繁进出视野造成的峰值。

## 一次治疗如何生效

以玩家对队友施放一次直接治疗为例。先沿正常命中路径阅读，再分别加入读条取消、治疗吸收和过量治疗。这样能够区分施法成功、目标命中、实际增加生命和客户端看到结果四个时点。

```mermaid
sequenceDiagram
    participant S as 会话处理器
    participant P as Spell
    participant U as Unit
    participant H as ScriptMgr
    participant C as 客户端
    S->>P: 构造施法与目标并准备
    alt 前提不满足或施法中止
        P-->>S: 结束本次施法
    else 到达目标效果阶段
        P->>P: 计算目标治疗量
        P->>U: HealBySpell
        U->>H: ModifyHealReceived
        H-->>U: 返回调整后的治疗量
        U->>U: 吸收计算和实际生命变更
        U-->>C: 治疗日志
        U-->>P: 返回有效增量
    end
```

| 步骤 | 源码入口 | 阅读重点 |
| --- | --- | --- |
| 收到请求 | [HandleCastSpellOpcode](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/SpellHandler.cpp#L487) → [prepare 调用点](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/SpellHandler.cpp#L669) | 当前施法者、技能、目标从哪里取得 |
| 准备与执行 | [Spell::prepare](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L3624) → [Spell::cast](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L3984) | 准备、检查和真正执行如何分离 |
| 选择时机 | [立即处理](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L4310) 与 [延迟处理](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L4381) | 有飞行时间的效果可能稍后才处理目标 |
| 计算与结算 | [EffectHeal](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/SpellEffects.cpp#L1505)、[DoAllEffectOnTarget](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L2679) 和 [调用 HealBySpell](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Spell.cpp#L2921) | 效果函数有自己的执行阶段，逐目标结算还要处理命中等条件 |
| 改变生命 | [Unit::HealBySpell](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Unit/Unit.cpp#L8282) → [Unit::DealHeal](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Unit/Unit.cpp#L8023) | 回调调整、治疗吸收、有效增量、日志有明确顺序 |

假设进入 `HealBySpell` 时治疗量为 500，模块调整为 600，吸收消耗 100，目标只缺 180 点生命，且没有其他修正。此例能够真正恢复 180 点。若统计“有效治疗”，在 `ModifyHealReceived` 里累计 600 会把吸收和过量部分也算进去。要先确定指标对应哪个时间点，再选钩子。

持续治疗还要读 [Aura 的生命周期](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Auras/SpellAuras.cpp) 和 [周期治疗处理](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Spells/Auras/SpellAuraEffects.cpp#L6630)。一次施法可能创建一个持续状态，后续触发多次治疗。按施法次数扣资源与按有效治疗量计分应选不同位置。

## 内容与人工智能

一只生物“是什么”“遇到事件做什么”“整个副本进入哪一阶段”可以分给三种不同载体。这样更容易让许多普通生物复用机制，又能为特殊遭遇保留完整的状态控制。

| 需求 | 优先阅读 | 为什么 |
| --- | --- | --- |
| 修改一类生物的基础配置 | [creature_template](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_world/creature_template.sql) 和 [ObjectMgr](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Globals/ObjectMgr.cpp) | 已有字段能表达时，直接复用加载与生成逻辑 |
| 在某事件和条件成立时执行已有动作 | [smart_scripts](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_world/smart_scripts.sql) 和 [SmartAI](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/AI/SmartScripts/SmartAI.cpp) | 事件、动作和目标可以组合，方便批量配置 |
| 复杂的多阶段行为、重置和召唤协调 | [ScriptedCreature](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/AI/ScriptedAI/ScriptedCreature.cpp) 与 [具体首领脚本](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/boss_anomalus.cpp) | 条件和时序集中，方便追踪状态转换 |
| 多个首领和机关共享进度 | [InstanceScript](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp) | 状态属于整次实例，单只生物消失后仍需保留 |
| 多个区域统一启用节日活动 | [PlayerScript](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.h) 与 [WorldScript](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/WorldScript.h) | 规则跨越多个内容对象，适合用模块统一维护 |

读 [CreatureAISelector](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/AI/CreatureAISelector.cpp#L62) 时，把模板的 `AIName`、脚本返回的 AI 和宠物特殊分支一起看。只改了事件表却没有行为时，先确认生成对象最终选到了哪一种 AI。之后再核对事件条件、目标和动作参数。

## 魔枢副本案例

魔枢适合用来理解**保存事实与重建场景**。三个前置遭遇分别关联三个球体，球体全部完成后，最终首领的禁锢才有解除条件。这里至少需要记录“前置遭遇已完成”和“相应球体已使用”两种事实。

```mermaid
flowchart TD
    B["前置遭遇完成"] --> E["对应球体变为可交互"]
    E --> U["球体进度记为完成"]
    U --> Check{"三个球体都完成？"}
    Check -->|否| Wait["保留禁锢"]
    Check -->|是| Free["解除禁锢与不可攻击标志"]
    B --> Save["保存实例状态"]
    U --> Save
    Save --> Load["再次加载实例"]
    Load --> Restore["根据进度重建机关状态"]
    Restore --> Check
```

1. [instance_nexus 的 SetBossState](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L159) 先走基类逻辑。当相应前置遭遇完成，实例脚本找到对应机关并解除不可选择标志。
2. [SetData](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L140) 为三个球体分别设置进度。它们借用了遭遇状态机制，说明这里的状态槽也能代表机关。
3. [最终首领的 CanRemovePrison](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/boss_keristrasza.cpp#L100) 逐一检查球体状态。[RemovePrison](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/boss_keristrasza.cpp#L108) 负责调整单位标志与光环。
4. [基类 SetBossState](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L406) 区分加载阶段和运行期变化。正常有效的状态变化会触发 [SaveToDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L43)，使用实例 ID 更新角色库内的实例数据。加载分支可以设定状态并提前返回，避免把恢复过程重新当作一次游戏事件。
5. [读取存档](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L513) 时，`IN_PROGRESS`、`FAIL` 和 `SPECIAL` 会归回 `NOT_STARTED`。物件再次创建时，[OnGameObjectCreate](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L106) 再查前置进度和球体状态。

| 恢复时读到的事实 | 应观察到的结果 |
| --- | --- |
| 前置遭遇尚在进行，随后实例从存档重建 | 通用读取逻辑会将进行中的遭遇归回未开始 |
| 前置已完成，对应球体未使用 | 球体创建时能依据进度重新开放交互 |
| 三个前置已完成，只使用两个球体 | 最终解除条件仍不满足 |
| 三个球体都完成 | 球体检查通过，可进一步跟踪[首领恢复时的判断](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/boss_keristrasza.cpp#L66) |

设计自己的副本时，可以先列出“重启后玩家绝不能丢失的进度”。门当前的表现、临时召唤物和本轮计时器能从这些事实推导出来时，就能减少需要持久化的状态组合。

## 模块如何装配

AzerothCore 最值得单独研究的地方，是它把“我想安装一个功能”拆成构建、注册和运行三个阶段。举例来说，把一个文件夹放进 `modules/` 只能让它有机会被构建系统发现。玩家是否能收到欢迎语，还取决于加载函数、订阅的事件、配置和数据库内容。

```mermaid
flowchart TD
    Dir["模块目录与构建选项"] --> CMake["CMake 枚举并选择链接方式"]
    CMake --> Static["静态模块集合"]
    CMake --> Dynamic["动态目标"]
    CMake --> Off["禁用"]
    Static --> Loader["按模板生成加载代码"]
    Dynamic --> Loader
    Loader --> Func["模块入口函数"]
    Func --> Reg["构造脚本并注册感兴趣的钩子"]
    Core["游戏逻辑抵达调用点"] --> Dispatch["ScriptMgr 按事件分发"]
    Reg --> Dispatch
    Conf["配置和已加载的数据"] --> Action["执行扩展逻辑"]
    Dispatch --> Action
```

### 构建时如何找到入口

1. [modules/CMakeLists.txt](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/modules/CMakeLists.txt#L14) 收集模块列表，依据 `MODULES` 选择默认链接方式，并继续处理每个模块的选项。读到旧接口兼容分支时要留意它对链接方式的限制。
2. [ConfigureScriptLoader](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/modules/CMakeLists.txt#L133) 为相应目标准备声明和调用代码。常规命名规则是把目录名中的连字符换成下划线，前加 `Add`，后加 `Scripts`。
3. [静态集合与动态目标](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/modules/CMakeLists.txt#L191) 走不同的目标生成路径。对照 [ModulesLoader.cpp.in.cmake](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/modules/ModulesLoader.cpp.in.cmake) 就能看到 `AddModulesScripts()` 中留给生成代码的位置。
4. [worldserver 入口](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L274) 把 `AddScripts` 与 `AddModulesScripts` 分别交给脚本管理器。[Initialize](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgr.cpp#L124) 依次调用加载器，具体脚本在构造期间注册。

| 假设模块目录 | 常规生成规则期望的入口 | 后续工作 |
| --- | --- | --- |
| `skeleton-module` | `Addskeleton_moduleScripts()` | 模板中的实际入口再转到 `AddMyPlayerScripts()` |
| `mod-study-login` | `Addmod_study_loginScripts()` | 示例名称，由开发者在入口里组织具体脚本注册 |

第二行是命名练习。真实模块可以再调用多个内部注册函数，所以在源码中搜到一个 `Add...Scripts`，还需要确认它是生成加载器直接引用的外层入口，还是模块自己的内部函数。

### 一个独立模块的目录怎样读

下表把两个示例仓库中的文件归到同一张职责表里。具体文件名由模块自行选择，功能不需要的部分可以省略。

| 相对模块根目录的路径 | 在案例中负责什么 | 与核心的连接点 |
| --- | --- | --- |
| [src/MP_loader.cpp](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MP_loader.cpp#L11) | 欢迎语模块的装配入口 | 对接生成代码要求的函数名 |
| [src/MyPlayer.cpp](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp) | 登录行为、配置缓存和脚本注册 | 订阅玩家与世界钩子 |
| [data/sql/db-world/](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/data/sql/db-world/skeleton_module_acore_string.sql) | 提供默认文字和翻译 | 更新器将数据写入世界库 |
| [src/mod-double-xp-weekend.cpp](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L942) | 活动策略、玩家脚本、世界脚本和命令 | 同一模块注册多种脚本 |
| [conf/mod-double-xp-weekend.conf.dist](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/conf/mod-double-xp-weekend.conf.dist) | 提供活动时段、倍率与可选功能的配置模板 | 配置管理器读取选项，模块再决定怎样使用 |
| [README.md](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/README.md) | 说明功能和使用方式 | 帮助维护者理解安装条件和参数语义 |

### 什么可以独立变化

| 改动 | 应核对的环节 |
| --- | --- |
| 新增模块或修改模块目录名 | 重新配置构建，检查目标、生成代码、入口名与链接结果 |
| 更改 C++ 钩子实现 | 重新构建并部署相应产物，核对核心与模块接口版本 |
| 调整活动倍率 | 检查配置文件是否被加载、模块是否在重载时刷新缓存，以及是否有玩家级覆盖 |
| 增加一张模块表 | 确认更新器启用、目录被发现、目标库正确、迁移已执行 |
| 禁用或卸载模块 | 分别处理未来行为、现有角色数据、已写入的表和配置文件 |

动态构建选项本身不足以证明支持任意时刻热替换。模块在世界进程里调用核心对象，崩溃、阻塞和数据竞争会影响整个进程。要评估独立部署能力，还需要看具体版本的加载、卸载、对象持有和回调清理机制。

## 钩子的调用契约

这里的钩子是核心在特定位置主动调用的一组函数。理解它的最快路径是从调用点向两边各读几行。先看参数在调用前怎么得到，再看返回后哪个分支使用它。

### 注册表怎样缩小查找范围

[PlayerScript 构造函数](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L1018) 接受钩子编号列表。这个版本有个容易踩的细节，**传入空列表会启用全部可用的玩家钩子**。只关心登录时，可以显式给出 `PLAYERHOOK_ON_LOGIN`。

[ScriptRegistry::AddScript](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgr.h#L799) 会按脚本类别进行注册。普通脚本按钩子编号加入对应列表，部分需要稍后处理的脚本另走延迟分支。[分发宏](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgrMacros.h#L72) 可以直接遍历该事件的订阅者。于是一次登录主要遍历登录事件的订阅者，订阅全部事件的脚本也会计算在内。

### 四种常见行为

| 类型 | 真实入口 | 无订阅者时 | 多个订阅者如何影响结果 |
| --- | --- | --- | --- |
| 通知 | [OnPlayerLogin](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L230) | 继续核心流程 | 依次执行各自的副作用 |
| 引用参数修改 | [OnPlayerGiveXP](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L145) | 保留输入值 | 多个脚本接触同一个 `uint32& amount`，后者看到前者改过的值 |
| 许可检查 | [OnPlayerCanUseItem](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L730) | 默认允许 | 此调用将脚本返回值取反传入宏，任一脚本拒绝即可提前返回失败 |
| 条件触发 | [OnPlayerShouldBeRewardedWithMoneyInsteadOfExp](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L445) | 默认不触发 | 这里使用默认假宏，任一脚本返回真即可触发 |

两个布尔例子要对照 [宏定义](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgrMacros.h#L76) 阅读。只看到返回类型为 `bool`，无法确定 `true` 代表允许继续、请求替代处理，还是已经满足条件。短路还意味着排在后面的脚本可能根本不会执行。依赖每次都执行的统计工作应避开可能被短路的位置。

### 两个正确的模块为什么组合后结果不同

假设一笔经验为 100。模块甲将经验翻倍，模块乙将经验限制在 150 以内。下表是对共享引用的算术推演。

| 假设遍历次序 | 第一轮结果 | 最终结果 |
| --- | --- | --- |
| 甲再乙 | 200 | 150 |
| 乙再甲 | 100 | 200 |

若一定要保证 150 为最终上限，应让一处明确负责最终约束，或把倍率和上限收集后按统一规则计算。不要把当前恰好观察到的注册顺序写成永久契约。另一个典型风险是回调内部再次触发同类动作。写奖励扩展前，应该明确是否允许重入、怎样区分奖励来源，以及同一业务事件能否重复到达。

## 登录欢迎语

这个案例取自官方 [skeleton-module 模板](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/.github/README.md)。它只有很少的业务代码，却能贯穿 CMake、脚本注册、配置缓存、角色登录和本地化数据。

```mermaid
flowchart TD
    Entry["Addskeleton_moduleScripts"] --> Add["AddMyPlayerScripts"]
    Add --> W["MyWorldScript"]
    Add --> P["MyPlayer"]
    W -->|配置加载回调| Cache["缓存 MyModule.Enable"]
    Login["角色加载成功"] --> Hook["OnPlayerLogin"]
    P -.-> Hook
    Hook --> Enabled{"缓存开关启用？"}
    Cache --> Enabled
    Enabled -->|是| Msg["按编号发送系统消息"]
    Enabled -->|否| Done["不发送"]
    SQL["世界库字符串 35410"] --> Msg
```

| 跟踪环节 | 具体实现 | 出错时看到什么 |
| --- | --- | --- |
| 目录到入口 | [MP_loader.cpp](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MP_loader.cpp#L11) 提供 `Addskeleton_moduleScripts`，内部调用 `AddMyPlayerScripts` | 更改文件夹名后生成入口与实际定义可能不一致 |
| 构造脚本 | [MyPlayer.cpp 的注册函数](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp#L64) 构造 `MyPlayer` 和 `MyWorldScript` | 编译成功却没有对应订阅者，应确认入口实际被调用 |
| 读取选项 | [MyConfigData](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp#L22) 把 `MyModule.Enable` 映射到布尔缓存，读取时给出的后备值为真 | 仅删除配置项可能仍会发送消息 |
| 刷新缓存 | [MyWorldScript](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp#L50) 在配置处理回调中调用 [Initialize](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/common/Configuration/ConfigValueCache.h#L45) | 修改配置后应确认重载路径确实刷新了该值 |
| 收到事件 | [MyPlayer](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp#L36) 只订阅玩家登录，读取开关并向玩家会话发送系统消息 | 需区分正常登录与已有角色重连 |
| 查找文字 | [世界库 SQL](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/data/sql/db-world/skeleton_module_acore_string.sql) 写入 `acore_string` 及本地化记录 | 消息编号和库中条目不匹配时，先查目标库和迁移状态 |

**一个适合第一次调试的实验**　分别在模块入口、配置回调、玩家回调设断点。启动一次，正常登录甲和乙，再关闭开关并执行支持的配置重载，最后用丙登录。观察脚本构造、缓存更新、登录回调和实际发消息的次数为什么不同。关闭开关后，登录回调仍可以被调用，改变的是回调内部的决定。

模板用固定编号并先删除相同编号的旧记录。自行开发时应先确认编号归属，避免两个模块写入同一个字符串编号。模板的共享缓存适合全服开关，若想让每位玩家分别选择是否接收通知，状态就应当落在玩家维度。

## 周末经验奖励

第二个案例取自 [mod-weekend-xp](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/README.md)。这个版本还提供技能、声望和金钱等选项。这里先沿普通交任务路径看经验，再用金钱分支解释为什么有时需要两个钩子。

### 从奖励调用点读起

```mermaid
flowchart TD
    Q["任务处理器检查可领奖条件"] --> R["Player 奖励任务"]
    R --> X["计算基础经验并调用 OnPlayerQuestComputeXP"]
    X --> Branch{"满级或要求用金钱替代？"}
    Branch -->|是| Gold["计算满级替代金钱"]
    Branch -->|否| Mod["OnPlayerGiveXP 修改本次经验"]
    Mod --> Give["Player::GiveXP 继续校验和结算"]
    Gold --> Rest["继续其他任务奖励"]
    Give --> Rest
    Rest --> Finish["OnPlayerCompleteQuest"]
    Finish --> Bonus["可选的额外金钱处理"]
```

1. 典型的手动交任务入口在 [QuestHandler](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/QuestHandler.cpp#L282)。先检查能否领奖，之后进入 `RewardQuest`。其他来源也能进入奖励逻辑，调试时应记录来源。
2. [PlayerQuest.cpp](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerQuest.cpp#L759) 先检查任务是否已奖励过和任务类别。部分重复领取场景的基础经验为零。随后调用 `OnPlayerQuestComputeXP`。
3. 满级或满足替代条件时，核心进入金钱分支。普通经验分支会在 [调用 GiveXP 之前](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerQuest.cpp#L772) 区分普通任务与地下城查找器任务来源，并把经验按引用交给订阅者。
4. [模块的 PlayerScript](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L878) 把新值写回引用。[Player::GiveXP](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp#L2443) 还会检查零值、角色状态、经验开关、等级等条件，也可能继续修正数值。因此钩子输出值和最终经验增量需要分别记录。
5. 其他来源可以对照 [探索经验](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp#L6027) 与 [战场经验](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp#L6434)。想判断一个来源是否被模块覆盖，需要看该来源在调用 `GiveXP` 前有没有触发相应钩子。

### 模块内部怎样决定倍率

| 位置 | 判断 | 影响 |
| --- | --- | --- |
| [世界脚本](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L923) | 配置加载后调用 `LoadConfig`，世界更新中调用 `OnWorldUpdate` | 管理配置和活动状态相关工作 |
| [活动判定](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L777) | 先看 `AlwaysEnabled`，再看 `Enabled`，随后按星期和小时查表 | 常开选项会影响对总开关的理解 |
| [经验策略](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L85) | 检查经验功能、活动、起始区域要求、来源和等级上限 | 条件不满足时保留原值 |
| [个人倍率](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L734) | 处理玩家退出、个人设置与上限、额外活动条件 | 相同任务的两个玩家可能得到不同倍率 |
| [配置模板](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/conf/mod-double-xp-weekend.conf.dist) | 分别提供经验、活动日期、任务限定、等级上限和金钱开关 | 不同奖励类型可以分开测试 |

假设输入为 125，活动生效，角色符合要求，无其他模块或额外修正。倍率为 2 时，传回核心的是 250。若倍率为 1.5，结果 187.5 转为无符号整数后是 187。若原始值为 0，单纯乘倍率仍为 0。若走满级金钱分支，任务路径根本不会调用这一次经验修改。

### 为什么金钱奖励要跨两个钩子

[计算任务经验时](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L205)，模块判断当时是否应以金钱替代经验，并在玩家的 `CustomData` 里按任务编号暂存对应金额。[任务完成回调](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerQuest.cpp#L903) 到达后，模块再从 [Pending 中取出并删除记录](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L227)，复核功能开关、金额和游戏时间限制，最后尝试 [追加差额](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L258)。

这样做保存的是**决定走哪条分支时的角色状态**。例如一位角色恰好因本次任务升级到满级，事后只看等级可能把这次任务误判为满级交付。先记录当时的判断，再在完成阶段消费，就能分清这两种情况。

| 状态 | 归属 | 适合保留多久 |
| --- | --- | --- |
| 活动时段与通用选项 | 模块级配置 | 直到重载或下次配置变更 |
| 是否使用个人倍率 | 玩家设置 | 按玩家偏好管理 |
| 某个任务待处理的替代金额 | 玩家对象的 `CustomData`，再按任务编号区分 | 本次奖励流程内 |
| 已经获得的金币与经验 | 玩家角色状态 | 由角色保存机制持久化 |

删除临时记录可以减少同一进程内重复消费的机会。若要求进程崩溃后仍能证明某笔外部奖励只发过一次，还需要持久化的领取标识和一致的写入边界。这个临时映射本身无法提供跨重启保证。

## 数据库与迁移

### 为什么分成三个逻辑库

[StartDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L449) 将登录、角色、世界三个连接池交给 `DatabaseLoader`。这些库区分数据所有权和更新方式，不能仅凭库的数量判断进程或物理服务器数量。

| 逻辑库 | 典型数据 | 读写特点 |
| --- | --- | --- |
| `auth` | [账号](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_auth/account.sql)、[区服列表](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_auth/realmlist.sql) | 认证、区服选择和在线服务状态需要共享 |
| `world` | [生物模板](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_world/creature_template.sql)、[事件脚本](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_world/smart_scripts.sql)、本地化文字 | 大量内容在初始化时进入内存，改表后要确认何时重新加载 |
| `characters` | [角色](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_characters/characters.sql)、[物品实例](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_characters/item_instance.sql)、[背包关系](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_characters/character_inventory.sql)、[副本实例](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_characters/instance.sql) | 按角色或实例恢复，运行期持续变化，部分操作需要组合写入 |

把物品实例和格子位置分开，是为了能独立表达“物品具有哪些属性”和“它现在放在哪里”。同样，[角色与实例的绑定](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/data/sql/base/db_characters/character_instance.sql) 和实例进度也回答两个问题。玩家突然进了一个全新副本时，先确认绑定和实例 ID，再检查原有进度是否丢失。

### 模块 SQL 怎样被发现

```mermaid
flowchart TD
    List["构建时启用的模块清单"] --> Loader["数据库加载流程"]
    Loader --> Target["选定目标库"]
    Target --> Base["核心基础库与更新目录"]
    Target --> Search["查找模块 data/sql 下对应目录"]
    Base --> Compare["比对文件名、记录和摘要"]
    Search --> Compare
    Compare -->|已匹配| Skip["跳过已应用内容"]
    Compare -->|需要执行| Run["执行更新并记录状态"]
    Compare -->|文件名冲突| Err["报告重复文件名"]
```

| 阅读位置 | 需要验证的事实 |
| --- | --- |
| [DBUpdater](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/DBUpdater.cpp#L113) | 核心基础路径使用 `db_auth`、`db_world`、`db_characters`。目标库另有用于匹配模块目录的名称 |
| [UpdateFetcher 扫描模块](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L159) | 根据模块清单查找 `modules/<名称>/data/sql/` 下的目录，按目标库名称筛选。模板示例使用 `db-world` |
| [重名检查](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L96) | 同一轮更新中，不同路径下重名的文件也可能冲突。建议文件名包含模块名和版本序号 |
| [读取已应用记录](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L197) 与 [摘要比较](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L297) | 更新器维护名称和摘要，能识别部分重命名情况。启用相应检查时，[内容变化可能触发重新执行](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Updater/UpdateFetcher.cpp#L350) |
| [模块数据库加载回调](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/apps/worldserver/Main.cpp#L458) 与 [自定义表加载回调](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/World/World.cpp#L377) | 增加专用数据库、执行 SQL 迁移、把表中内容载入内存是三类不同工作 |

上图描述启用对应更新流程时的主要关系。真实部署还受更新配置、源目录和数据库可用性影响。新增模块后如果找不到表，可以依次核对启用清单、目标库、SQL 文件路径、更新记录、运行期加载函数。逐层确认比反复重启更容易发现问题。

**维护建议**　已经发布的迁移尽量保留原文，后续改动增加新文件。升级前在旧库副本验证数据保留，再验证空库初始化。回退二进制时另外核对表结构兼容性，禁用模块不会自动撤销已经写入的数据。

## 存档与交易

### 三个不同的时间点

角色内存改变、提交写入请求、数据库完成事务是三个时间点。客户端消息可以在其间发出。以角色保存为例，下面几条入口最终会在不同条件下汇合。

| 来源 | 源码 | 要注意的条件 |
| --- | --- | --- |
| 周期保存 | [PlayerUpdates](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerUpdates.cpp#L323) | 倒计时到期调用保存，保存逻辑重置下次时间 |
| 登出路径 | [WorldSession::LogoutPlayer](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp#L904) 与 [保存调用](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp#L1032) | 要看是否进入需要保存的退出分支 |
| 远距离传送 | [SaveToDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerStorage.cpp#L7258) 与 [延后操作](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp#L1719) | 可以先登记延后保存，避免在转场中直接保存当前状态 |
| 多项一起写 | [SaveToDB 的两个重载](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerStorage.cpp#L7244) 和 [背包保存](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerStorage.cpp#L7447) | 区分谁创建事务、哪些函数向事务追加语句、谁负责提交 |

### 一笔交易为什么需要同时看两位玩家

从 [HandleAcceptTradeOpcode](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L241) 进入。即使双方已在界面确认，核心仍需对当前物品与持有条件做检查，包括 [双方能否接收对方的物品](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L472)。以下只画同一角色库下的成功保存分支。

```mermaid
sequenceDiagram
    participant A as 玩家甲
    participant H as 交易处理器
    participant B as 玩家乙
    participant Q as 数据库任务队列
    participant D as 角色库
    A->>H: 确认交易
    B->>H: 确认交易
    H->>H: 复核条件并调整双方持有状态
    H->>H: 双方背包与金币写入同一事务
    H->>Q: 提交事务任务
    par 客户端通知
        H-->>A: 交易完成
        H-->>B: 交易完成
    and 数据库执行
        Q->>D: 执行事务
        D-->>Q: 返回执行结果
    end
```

- **同库路径**　[两次 SaveInventoryAndGoldToDB](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L709) 使用同一个事务对象。这给数据库中的双方变更提供了共同的提交边界。
- **特殊跨服路径**　[分支条件](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L553) 同时判断跨服环境和双方区服标识。[对应保存逻辑](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L696) 将双方分开提交。分析这个版本时，不能把普通路径的单事务结论推广到所有交易。
- **通知与提交结果**　[CommitTransaction](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Database/DatabaseWorkerPool.cpp#L248) 将任务放入队列。[TransactionTask::Execute](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/database/Database/Transaction.cpp#L96) 执行数据库工作。处理器随后 [发送完成状态](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/TradeHandler.cpp#L716)，该调用点没有先等待数据库成功回执。图中两条并行路径的结束顺序不确定。

如果模块为每次成功交易另外发放积分，首先要定义“成功”究竟指哪一步。若积分和交易必须共同生效，需要考虑能否把积分变更纳入同一持久化边界。若积分在另一个系统，则要设计可识别同一笔业务的记录、重试与核对流程。这是扩展设计建议，不能从普通交易处理器直接推断已有跨系统保证。

## 故障定位与验证

### 从症状选择观察点

| 症状 | 第一处观察点 | 接下来怎样缩小范围 |
| --- | --- | --- |
| 模块源码已放入目录，服务器没有功能 | 构建输出和生成加载器 | 入口是否匹配，脚本是否构造，实际运行的产物是否更新 |
| 玩家登录却没有欢迎语 | 登录分支、钩子订阅和配置缓存 | 回调进入后再查消息编号、目标库与本地化 |
| 周末只有部分角色拿到加成 | 记录来源、活动判定、等级、个人倍率 | 比较钩子输入、输出与最终经验变化，确认是否走了金钱分支 |
| 单张地图拖慢全服 | 地图任务耗时分布与等待时间 | 按地图 ID、实例 ID 区分热点，再看对象数量、AI、寻路和脚本耗时 |
| 看见角色却看不到生命变化 | 目标真实生命、观察关系、更新对象集合 | 分开验证有效治疗、字段更新、发送过滤器和实际接收者 |
| 重启后机关状态异常 | 绑定、实例 ID、保存数据 | 依次核对读取时的状态转换、物件创建和最终条件判断 |
| 交易界面已成功但重登后数据不符 | 双方物品实例、位置、金币以及事务路径 | 关联任务入队记录、执行结果，确认同库或跨服分支 |

### 一组能区分原因的实验

以下为可在隔离测试服执行的验证设计，预期来自源码推演。每次只改变一个变量，记录核心版本、模块版本和配置。不要用真实玩家资产验证异常中断。

| 实验 | 对照组 | 观察结果应能回答什么 |
| --- | --- | --- |
| 登录与重连 | 正常选角、短时中断后重新接管、完全登出后再登录 | 是否走相同登录回调，欢迎语与发奖能否共用触发时机 |
| 地图调度 | 普通地图、战场、地下城分别记录一段时间 | `s_diff` 和 `t_diff` 的分布、玩家更新与实例脚本更新次数是否不同 |
| 经验来源 | 相同倍率下分别取得任务、探索、战场经验，切换任务限定 | 是调用者没有发钩子，还是模块过滤了来源 |
| 满级边界 | 领取前已满级、本次刚好升满、领取后仍未满级 | 暂存的替代金额是否来自领取前的判断 |
| 模块组合 | 单独启用两个经验扩展，再组合启用 | 修改引用后的最终结果是否受遍历顺序影响 |
| 副本恢复 | 分别在完成前置、使用两球、使用三球后保存并重新加载 | 数据恢复和场景重建能否得出相同的可交互状态 |
| 数据升级 | 空库首次加载、旧库升级、相同版本再次运行 | 是否出现重复数据、文件名冲突或遗漏的历史迁移 |

性能诊断建议将每轮世界耗时、单张地图耗时、地图等待时间、回调次数和耗时、数据库队列等待、按观察者发送的字节数分开记录。世界耗时已包含部分等待，直接累加各线程耗时会重复计数。比较平均值之外，也要观察最慢的少数轮次发生在哪张地图、哪个事件和哪个扩展。

## 与前两篇对照

[Dedicated Server 详细设计](Dedicated-Server.md) 给出可选的通用设计。[TrinityCore 导读](TrinityCore.md) 与本文分别观察两个固定版本。对照的价值在于理解同一个问题可以放在不同边界解决。

| 设计问题 | 前两篇的切入点 | AzerothCore 这次应关注什么 |
| --- | --- | --- |
| 服务器怎样推进时间 | [通用模拟主循环](Dedicated-Server.md#模拟主循环) 与 [TrinityCore 地图计时](TrinityCore.md#世界循环与线程模型) | `MapMgr` 分组轮转，同一张地图的玩家更新与完整地图更新使用不同的时间参数 |
| 扩展规则放在哪里 | [TrinityCore 脚本与 AI](TrinityCore.md#脚本与人工智能) | 沿独立模块目录、加载器、订阅列表、调用宏、配置和 SQL 追到业务结果 |
| 一次治疗如何通知其他人 | [通用治疗路径](Dedicated-Server.md#一次治疗的完整路径) 与 [TrinityCore 直接治疗](TrinityCore.md#一次治疗如何生效) | 区分接收治疗修改、吸收、有效增量、日志和各观察者的字段更新 |
| 副本如何跨重启恢复 | [TrinityCore 的魔枢](TrinityCore.md#魔枢副本案例) | 分别跟踪遭遇和球体状态，再看物件重新创建时依据什么开放交互 |
| 多人资产何时一起生效 | [TrinityCore 任务与交易](TrinityCore.md#任务与交易) | 普通同库路径共享事务，该版本还需要识别特殊跨服分支，以及异步提交和通知的时序 |

### 哪些设计值得复用

| 值得借鉴 | 适用前提 | 照搬时容易忽略的成本 |
| --- | --- | --- |
| 把内容、核心机制和跨内容扩展分开 | 同一套规则要服务大量内容或多种运营配置 | 需要维护脚本接口、资源编号和数据版本 |
| 按事件建立订阅索引 | 有大量扩展，而且经常只关心少数事件 | 默认全订阅、可变引用和隐式次序会增加运行与排查成本 |
| 按地图组织模拟与并行工作 | 空间区域之间大部分时间可独立推进 | 超大热点地图、跨区协作、共享状态仍需要单独处理 |
| 保存关键事实，按事实恢复运行对象 | 可以清楚区分永久进度和临时场景 | 新版本必须能够解释旧进度，状态含义需要长期稳定 |
| 将配置、代码和迁移共同交付 | 有独立迭代或可选安装的功能 | 关闭开关、卸载代码、回退数据需要各自的方案 |

最重要的判断是**谁拥有最终决定权**。例如模块可以建议经验倍率，任务系统决定是否走经验分支，角色系统决定能否获得经验，持久化系统决定哪些状态已写入。把这几种决定分清，才能判断一项新需求该修改哪里。

## 源码练习

建议按下列顺序做四轮阅读。每轮都以能回答一个具体问题为结束条件。

| 轮次 | 打开的源码 | 读完尝试回答 |
| --- | --- | --- |
| 1 | [脚本初始化](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptMgr.cpp#L124) → [模板入口](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MP_loader.cpp#L11) → [玩家脚本](https://github.com/azerothcore/skeleton-module/blob/69c25965ab9832d134c1fa5bf1245f227ab82b37/src/MyPlayer.cpp#L36) → [登录调用点](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/CharacterHandler.cpp#L1173) | 同一个脚本对象为什么能服务多位玩家？哪些变量不能放在共享脚本成员上？ |
| 2 | [操作码表](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/Protocol/Opcodes.cpp#L433) → [会话过滤器](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Server/WorldSession.cpp#L68) → [地图更新](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Maps/Map.cpp#L440) → [施法入口](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Handlers/SpellHandler.cpp#L487) | 某轮没有更新 NPC，为什么仍然可能执行玩家的施法请求？ |
| 3 | [任务奖励](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/PlayerQuest.cpp#L759) → [经验钩子](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Scripting/ScriptDefines/PlayerScript.cpp#L145) → [倍率策略](https://github.com/azerothcore/mod-weekend-xp/blob/d0ae9c6967bab0f901ac06b3bdd0745edeae676c/src/mod-double-xp-weekend.cpp#L85) → [经验结算](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Entities/Player/Player.cpp#L2443) | 一笔经验在哪里可以变成零，在哪里会绕过倍率计算，哪里仍能拒绝入账？ |
| 4 | [实例状态变化](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L406) → [保存](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L43) → [恢复](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/game/Instances/InstanceScript.cpp#L475) → [机关重建](https://github.com/azerothcore/azerothcore-wotlk/blob/35e05f37195d7c674e96b9f2d7f08d726a79a794/src/server/scripts/Northrend/Nexus/Nexus/instance_nexus.cpp#L106) | 哪些事实必须存下来，哪些状态可以等到对象出现时重新计算？ |

最后做一道设计题。假设需要“每位角色每周第一次完成某个副本时多发一份奖励”。先写出角色、周期、副本与完成条件，再分别标出触发位置、重复判断、奖励写入、掉线恢复和版本升级。若答案只有一个 `OnPlayerLogin` 或一个进程内布尔变量，尝试解释换角色、换实例、重启和奖励写入失败后会发生什么。能解释这些情况，才算真正理解模块与核心的分工。

## 参考与版本

| 来源 | 本文使用的版本 | 用途 |
| --- | --- | --- |
| [azerothcore-wotlk](https://github.com/azerothcore/azerothcore-wotlk) | [35e05f3719](https://github.com/azerothcore/azerothcore-wotlk/commit/35e05f37195d7c674e96b9f2d7f08d726a79a794) | 世界服务、调度、玩法、脚本系统与存储 |
| [skeleton-module](https://github.com/azerothcore/skeleton-module) | [69c25965ab](https://github.com/azerothcore/skeleton-module/commit/69c25965ab9832d134c1fa5bf1245f227ab82b37) | 最小模块的加载、配置、登录通知和 SQL |
| [mod-weekend-xp](https://github.com/azerothcore/mod-weekend-xp) | [d0ae9c6967](https://github.com/azerothcore/mod-weekend-xp/commit/d0ae9c6967bab0f901ac06b3bdd0745edeae676c) | 经验倍率、个人设置、任务奖励和跨回调状态 |
| AzerothCore 官方 Wiki | [模块结构](https://www.azerothcore.org/wiki/the-modular-structure) · [创建模块](https://www.azerothcore.org/wiki/create-a-module) · [脚本钩子](https://www.azerothcore.org/wiki/hooks-script) | 理解约定和开发流程，页面可能随项目更新 |

本文基于上述三个仓库的源码静态阅读。模块独立演进，文中没有对这三个提交进行联合编译、开服测试或性能实测。若切换版本，优先重新确认操作码处理标记、脚本签名、加载器命名和数据库迁移规则。

[返回学习目录](README.md) · [Dedicated Server 详细设计](Dedicated-Server.md) · [TrinityCore 架构与源码导读](TrinityCore.md)
