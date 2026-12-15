# DDNet 多人协作竞速游戏详细设计

**设计目标是让多名玩家在同一套物理规则下精确配合。** 每个人操作自己的角色时都需要即时反馈，角色之间能互相带动，而一次合作是否完成、用时多少，必须由服务器给出一致的结果。

假设甲和乙一起闯关。甲起跳时，乙在空中拉了甲一下。甲的电脑先按自己知道的输入算出了落点，但乙的动作稍晚才传过来。此时甲已经看见自己落地，服务器却判定甲落在平台边缘。画面该怎样纠正？两人先后越过终点，应该用谁的时间？如果两人只通过一半就退出，第二天又要恢复哪些状态？

这三个问题对应三种不同的结果。**客户端预测负责眼前的手感，服务端模拟决定世界事实，竞速和存档系统决定哪些事实值得长期保留。** 本文用这次双人闯关串起整个设计，具体实现依据 [DDNet 固定提交 ff1e4dbd35](https://github.com/ddnet/ddnet/tree/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4)。为方便学习，先给出模块边界和设计理由，再通过调用顺序、算例和源码入口验证。

## 阅读路线

| 想弄清楚的问题 | 建议阅读 |
| --- | --- |
| 为什么要共享模拟，又保留服务端裁决 | [设计初衷](#设计初衷) · [从问题推导架构](#从问题推导架构) · [整体架构](#整体架构) |
| 一名玩家的状态放在哪里，代码如何分层 | [状态归属](#状态归属) · [目录结构](#目录结构) · [模块协作](#模块协作) |
| 从入场到一次输入生效经历哪些步骤 | [启动与入场](#启动与入场) · [模拟主循环](#模拟主循环) · [输入与消息通道](#输入与消息通道) |
| 如何保证跳跃与关卡判定一致 | [共享角色模拟](#共享角色模拟) · [地图与关卡规则](#地图与关卡规则) |
| 服务器怎样发送世界状态，丢包后如何继续 | [可见范围与快照](#可见范围与快照) · [差量编码与丢包恢复](#差量编码与丢包恢复) |
| 甲为什么能马上起跳，乙的动作怎样加入预测 | [客户端预测与校正](#客户端预测与校正) · [队友提前输入与画面平滑](#队友提前输入与画面平滑) · [双人起跳的完整路径](#双人起跳的完整路径) |
| 两人如何共同计时、提交成绩和中途续玩 | [队伍与竞速计时](#队伍与竞速计时) · [完赛与成绩持久化](#完赛与成绩持久化) · [队伍存档与读档](#队伍存档与读档) |
| 掉线后能恢复什么，如何回看一次挑战 | [断线与恢复](#断线与恢复) · [回放与运行记录](#回放与运行记录) |
| 如何配置、部署并隔离故障 | [配置与版本兼容](#配置与版本兼容) · [线程与故障边界](#线程与故障边界) · [部署与扩容](#部署与扩容) |
| 怎样验证、对照和独立实现 | [诊断与验证](#诊断与验证) · [架构取舍与对照](#架构取舍与对照) · [学习与实现顺序](#学习与实现顺序) · [参考与版本](#参考与版本) |

第一次阅读可以先跟着甲完成一次起跳，理解输入如何变成位置。第二次把乙的动作加入推演，观察哪些条件会令预测失效。最后走到双人完赛与中途存档，区分一次模拟、一次网络同步、一次数据库提交各自保证了什么。

## 设计初衷

DDNet 是一款以多人协作通过二维地图为核心的开源游戏。地图设计者安排平台、冻结区、传送和开关，队伍成员要靠移动、跳跃与相互牵引完成连续动作。理解它的技术价值，可以从“怎样在有延迟的情况下让玩家还能准确配合”开始。

| 玩法约束 | 直接遇到的问题 | 设计选择 |
| --- | --- | --- |
| 跳跃和落点对时机敏感 | 若等待往返网络消息，玩家操作会明显滞后 | 客户端保留输入历史，复用角色核心提前模拟 |
| 队友可以改变自己的运动 | 单独预测一个角色可能错过关键作用力 | 客户端建立包含相关实体、碰撞与队伍条件的预测世界 |
| 线路和时间可比较 | 每台电脑实际渲染帧率不同 | 服务端采用固定模拟步，用 Tick 差表达竞速时间 |
| 同图多队同时挑战 | 一队的机关、进度和交互不能随意影响另一队 | 共用地图与世界，在队伍规则和机关状态上隔离 |
| 网络带宽与更新次数有限 | 整个世界每步完整广播开销大 | 按接收者构造状态快照，以确认过的历史快照为基准发送差量 |
| 通关成绩要保留，复杂关卡需要中途离开 | 显示位置、续玩进度和排行榜的保存要求不同 | 区分运行态快照、队伍存档、成绩和回放 |

### 这套架构的适用范围

最适合借鉴的是高交互的实时平台游戏、动作竞速、合作解谜和需要客户端即时反馈的多人游戏。若游戏主要是回合决策，维护完整的客户端预测世界可能过重。若游戏要允许玩家大规模永久修改地形，地图本身还要增加独立的变化同步与区域持久化机制，可以与 [Luanti 的体素世界设计](Luanti.md#体素世界的数据模型) 对照。

## 从问题推导架构

### 为什么输入、快照和预测要同时存在

考虑三种设计方案。共同的判断标准是操作反馈、多人一致性，以及某个客户端网络变差时其他玩家受什么影响。

| 方案 | 本地反馈 | 多人配合的处理 | 需要承担的成本 |
| --- | --- | --- | --- |
| 服务器每次算完再显示 | 依赖往返延迟 | 每次看到的结果都来自服务器 | 对精确跳跃不够灵敏 |
| 所有人收齐同一步输入再推进 | 简单实现中会受最晚输入影响 | 相同初值、输入和算法可得到一致结果 | 要处理慢客户端、缺失输入、确定性与中途加入 |
| 服务端持续推进，客户端预测后校正 | 本地输入可立即进入预测 | 根据最新权威状态和已知输入修正差异 | 需要历史输入、快照缓存、预测世界和表现平滑 |

DDNet 的主路径属于第三种。用户操作以输入形式上行，服务器据此推进并回传状态，客户端还可以得到部分其他玩家的提前输入。判断一套网络模型时，应看**当输入缺失、状态冲突时谁继续推进，谁负责纠正**。单看上传了输入，不能判定它使用了等待全员输入的帧同步。

### 为什么需要三个时间坐标

| 时间 | 回答的问题 | 谁维护 |
| --- | --- | --- |
| 权威模拟 Tick | 第几步发生了起跳、接触机关或完赛？ | 服务端运行循环 |
| 客户端游戏时间 | 当前用哪两份已经收到的快照展示世界？ | 客户端快照队列与游戏时钟 |
| 客户端预测时间 | 当前本地输入应该提前算到哪一步？ | 客户端预测时钟与历史输入 |

渲染帧是读取这些状态并画出画面的机会。它可以比模拟步更频繁，也可能因为机器负载短暂停顿。把渲染帧数直接作为竞速时间，会让同一段动作受设备性能影响。

### 先确定哪些状态值得共享

双方都需要知道地面在哪里、当前速度如何变化、角色是否还能起跳，因此碰撞、移动参数和角色核心适合共享。只有服务器掌握所有连接、队伍进度和成绩提交条件，因此结算属于服务器。摄像机、界面与显示位置的平滑则由客户端自己处理。这条分界线决定了源码中 `engine`、`game` 和双端实现的布局。

## 整体架构

### 系统全景

```mermaid
flowchart TD
    A["客户端甲"] <-->|输入、消息和快照| H["专用服务器"]
    B["客户端乙"] <-->|输入、消息和快照| H
    Browser["服务器浏览器"] -.-> Directory["服务器列表服务"]
    H -.->|发布可发现信息| Directory
    H --> Context["游戏上下文与竞速规则"]
    Context --> World["权威游戏世界"]
    Context --> Team["队伍、计时和存档"]
    World --> Map["关卡与碰撞数据"]
    Team --> Jobs["成绩与存档任务"]
    Jobs --> DB[("数据库")]
    Context --> Hist["可选的运行记录"]
```

服务器列表解决“去哪台服务器”，实时连接解决“这一步做什么”，数据库解决“哪些记录能在之后查询或恢复”。加入已有地址的服务器时，实时操作不需要经过列表服务中转。可以从 [服务器注册](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/register.cpp) 和 [客户端服务器浏览器](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/serverbrowser.cpp) 看这条辅助路径。

### 一张地图内的协作关系

```mermaid
flowchart TD
    Network["引擎收包与输入历史"] --> Server["CServer 时间与连接"]
    Server --> Game["CGameContext 游戏上下文"]
    Game --> Players["CPlayer 玩家状态"]
    Game --> Ctrl["竞速模式控制器"]
    Game --> World["CGameWorld 实体调度"]
    Players --> Char["CCharacter 当前角色"]
    World --> Char
    Char --> Core["CCharacterCore 角色模拟"]
    Core --> Collision["碰撞、调参和队伍交互"]
    Char -->|触碰地图规则| Ctrl
    Ctrl --> Teams["CGameTeams 团队进度"]
    Teams --> Score["成绩和存档请求"]
    Game -->|按接收者提取状态| Server
```

图中大部分模块位于同一个游戏服务器进程。游戏上下文提供各模块协作的入口，世界负责实体推进，控制器决定某一类地图行为在竞速模式中的含义。若只追踪 `CServer`，会看到协议和调度，看不到两人为什么需要同时满足完赛条件。

### 双端的依赖方向

```mermaid
flowchart TD
    Server["服务端角色与规则"] --> Core["共享角色核心"]
    Predict["客户端预测角色与规则"] --> Core
    Core --> Map["碰撞和地图查询"]
    Core --> Team["队伍交互条件"]
    Core --> Tune["运动参数"]
    Server --> Result["计时与成绩提交"]
    Predict --> View["显示位置和特效"]
    Protocol["输入与快照对象定义"] --> Server
    Protocol --> Predict
```

共享的源代码会分别编进客户端和服务器。运行时每端有自己的对象与数据。相同函数只在初始状态、输入、地图查询、参数和执行顺序都一致时，才有机会给出一致结果。

## 状态归属

### 一个人在服务器上为什么有多种对象

| 载体 | 持有的事实 | 生命周期与失效条件 |
| --- | --- | --- |
| [CServer::CClient 所在的引擎连接层](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.h) | 连接阶段、网络版本、输入环形缓冲、最近确认的快照 | 对应当前连接槽位，断开、重新初始化或切图会改变可用状态 |
| [CPlayer](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.h) | 玩家当前选择、旁观与重生相关状态、当前角色引用 | 已进入服务端游戏逻辑的玩家可以暂时没有活动角色 |
| [CCharacter](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.h) | 世界中的角色实体、冻结和竞速相关状态 | 角色生成后存在，可以消失、重生或按规则恢复 |
| [CCharacterCore](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.h) | 位置、速度、跳跃、牵引和有关运动条件 | 可存在于权威角色、客户端预测副本或服务端推算副本中 |
| [CGameTeams](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.h#L20) | 谁属于哪队、谁碰过起点和终点、队伍阶段、保存任务 | 由当前地图和队伍成员关系驱动 |
| [CSaveTeam 与 CSaveTee](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.h) | 为续玩挑选的队伍和成员数据 | 可序列化并在另一次运行中重新对应到当前角色 |

例如甲暂时没有活动角色，服务器仍需维护其连接和玩家状态。甲重新获得角色后，不应把上一次角色对象的内存地址当成稳定身份。队伍存档还要处理新连接槽位与旧队员的对应关系。

### 两队为什么可以共用同一关卡

设红队和蓝队分别站在同一扇门前。门的位置与地图结构可以共享。若红队已经激活对应开关、蓝队还没激活，则要以队伍为索引解释机关状态。其次，角色之间能否相互作用还要查询 [CTeamsCore](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/teamscore.cpp#L36)。最后，某位玩家能否看见另一个角色，要看快照的接收者过滤。

| 维度 | 对红队和蓝队意味着什么 | 改动时应检查 |
| --- | --- | --- |
| 空间 | 同一地图、同一坐标系 | 地图层和几何查询 |
| 物理交互 | 同位置不一定发生相互作用 | 队伍、单独区域及角色状态 |
| 机关 | 同一编号可以有不同的队伍状态 | 开关索引、所属队伍和到期时间 |
| 可见性 | 观察者可能看到无法互动的对象 | 接收者、旁观目标、显示设置与空间裁剪 |
| 进度 | 各队有自己的起跑、完赛和中途存档 | 队伍状态机与成员集合 |

因此一个 DDNet 协作队伍不能直接等同于一个独占游戏进程或一份完全复制的地图。共享世界节省重复加载成本，代价是每条与队伍有关的查询都需要带上正确的上下文。

## 目录结构

### 从构建目标看分层

建议先打开 [根构建文件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt)，找到 [共享代码](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt#L2449)、[客户端](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt#L2601)、[服务端玩法](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt#L3170) 和 [测试](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt#L3456) 的源文件清单。DDNet 的物理共享来自真实的共同源文件，客户端和服务器还分别有自己的世界与角色封装。

| 目录 | 作用 | 适合从这里追踪的问题 |
| --- | --- | --- |
| `src/base/` | 时间、网络、平台等基础能力 | [高精度时间](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/base/time.cpp) 和 [网络基础](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/base/net.cpp) |
| `src/engine/` | 游戏与引擎之间的接口、服务获取和运行期边界 | [服务端接口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server.h) · [客户端接口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client.h) · [Kernel](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/kernel.h) |
| `src/engine/shared/` | 协议、连接、数据包、快照、配置、地图文件、回放等 | [网络](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/network.cpp) · [快照差量](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/snapshot.cpp) · [数据文件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/datafile.cpp) |
| `src/engine/server/` | 专服启动、连接状态、收包、主循环、快照和服务器注册 | [main.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp) · [server.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp) |
| `src/engine/server/databases/` | 数据库连接、异步任务和具体后端 | [连接池](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp) · [SQLite](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/sqlite.cpp) · [MySQL](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/mysql.cpp) |
| `src/engine/client/` | 客户端运行、连接、地图接收、时间调节与图形提交 | [客户端循环](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp) · [时钟](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/smooth_time.cpp) · [图形提交](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/graphics_threaded.cpp) |
| `src/game/` | 双端共享的角色运动、地形、队伍交互和内容定义 | [gamecore](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp) · [collision](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/collision.cpp) · [teamscore](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/teamscore.cpp) |
| `src/game/server/` | 服务端游戏上下文、世界、玩家、竞速队伍和结算 | [gamecontext](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp) · [gameworld](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gameworld.cpp) · [teams](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp) |
| `src/game/server/gamemodes/` | 不同模式如何解释地图和比赛规则 | [DDNet 模式](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/ddnet.cpp) · [模式示例](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/mod.cpp) |
| `src/game/server/entities/` | 在权威世界中更新和生成快照的实体 | [角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp) · [门](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/door.cpp) · [拾取物](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/pickup.cpp) |
| `src/game/client/` | 游戏客户端总协调、快照解释、预测与渲染状态选择 | [gameclient.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp) · [组件接口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/component.h) |
| `src/game/client/prediction/` | 用已知服务器状态建立本地世界，向未来重演 | [预测世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/gameworld.cpp) · [预测角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/entities/character.cpp) |
| `src/game/client/components/` | 输入、镜头、角色绘制、界面、聊天和幽灵轨迹 | [控制](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/controls.cpp) · [玩家渲染](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/players.cpp) · [HUD](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/hud.cpp) |
| `src/game/editor/` | 可视化地图与关卡编辑 | [编辑器入口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/editor/editor.cpp) |
| `datasrc/` | 用结构化描述生成网络对象和消息相关代码 | [协议定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py) · [代码生成](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/compile.py) · [另一协议的定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/seven/network.py) |
| `data/` | 运行所需的地图、资源和示例配置 | [专服配置示例](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/data/autoexec_server.cfg) |
| `src/test/` | 对世界行为、网络编码、快照和成绩等做回归验证 | [世界测试](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/gameworld_test.cpp) · [快照测试](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/snapshot_test.cpp) · [成绩测试](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/score_test.cpp) |

### 同名文件怎样读

| 目标 | 服务端 | 客户端 | 共同依据 |
| --- | --- | --- | --- |
| 模拟角色 | [角色实体](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L846) | [预测角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/entities/character.cpp#L629) | [共享物理核心](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L195) |
| 推进实体 | [权威世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gameworld.cpp#L246) | [预测世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/gameworld.cpp#L233) | 实体阶段、运动规则、地图和队伍条件 |
| 提取或恢复状态 | [OnSnap](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4680) | [OnNewSnapshot](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L1692) | [对象类型与字段](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py#L184) |
| 解释操作 | [输入回调](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1593) | [采集输入](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/controls.cpp#L241) | [PlayerInput 定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py#L113) |

目录结构传达了一个重要边界。修改跳跃公式时，先检查共享核心。修改完赛资格时，先进入服务端模式和队伍规则。修改画面平滑时，先查看客户端用于渲染的位置来源。三项需求都可能表现成“角色不对”，修改位置却完全不同。

## 模块协作

### 每个模块对外承诺什么

| 模块 | 输入 | 产出 | 需要处理的异常或边界 |
| --- | --- | --- | --- |
| 输入采集 | 按键、方向、当前控制对象 | 可按 Tick 记录的输入结构 | 输入没有变化、切换控制对象、未就绪 |
| 引擎连接 | 消息、目标 Tick、快照确认 | 可交给当前连接和游戏逻辑的数据 | 输入迟到、当前没有新输入、连接阶段不符 |
| 游戏上下文 | 当前 Tick、连接事件、玩家与地图 | 调用世界、控制器、玩家和状态采集 | 暂停、切图、玩家退出 |
| 世界调度 | 各类实体和本步输入 | 实体更新、延后阶段和移除处理 | 回调期间实体可能失效 |
| 角色核心 | 上一步状态、控制输入、地图与队伍查询、运动参数 | 新速度、运动状态和位置 | 与其他角色的先后顺序、量化边界 |
| 竞速控制器 | 角色经过的地图区域、模式配置 | 触发起点、终点和队伍规则 | 模式限制、存档处理中、成员不齐 |
| 快照构造 | 当前世界、接收者、可用历史 | 该客户端需要的状态及差量 | 历史基准缺失、数据过大、客户端版本差异 |
| 客户端预测 | 已解释的快照、历史输入、部分远端动作 | 预测世界和渲染用状态 | 预测不一致、事件重复、实体消失 |
| 成绩与存档 | 符合条件的完成记录或队伍状态副本 | 后台任务及其结果 | 失败、重复请求、结果返回时队伍变化 |

### 用一条请求看同步调用和延迟处理

甲按下跳跃。控制组件把操作写成输入，客户端记录历史并发送。服务端取到消息后可立即把输入交给相应入口，但角色运动仍要在服务端模拟步内推进。落地后若碰到终点，模式控制器把事实交给队伍系统。只有条件满足时才会创建成绩任务。客户端看到运动结果和数据库确认成绩成功，可能发生在完全不同的时点。

由此可以把模块通信分成三类。第一类是本步需要立刻得到结果的函数调用，例如地面碰撞查询。第二类是带有 Tick 的输入和快照，允许跨网络延迟到达。第三类是可能在多个模拟步后才完成的后台任务，如保存成绩。每类通信需要的身份、时钟和失败处理都不同。

## 启动与入场

### 专服启动时装配什么

| 阶段 | 入口 | 完成后的条件 |
| --- | --- | --- |
| 建立引擎对象 | [专服 main](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L54) 与 [创建服务器](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L111) | 有承接网络连接和时间推进的服务端实例 |
| 注册服务与游戏接口 | [接口注册](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L115) 与 [创建游戏服务](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L164) | 引擎能调用游戏逻辑，游戏侧能获取运行需要的服务 |
| 进入运行循环 | [调用 Run](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L221) → [CServer::Run](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3366) | 进程开始处理地图、连接、更新和关闭条件 |
| 建立关卡环境 | [CGameContext::OnInit](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4158) → [初始化图层、碰撞与世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4197) | 已能用统一坐标查询关卡 |
| 应用规则 | [加载地图设置](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4252) 和 [选择模式控制器](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4274) | 当前地图具备相应调参和竞速规则 |

这里要区分服务器的长期生命周期与某一张地图的生命周期。同一进程可以更换地图，上一关的活动实体和调参不能被当成下一关的有效状态。凡是缓存了地图索引、区域设置或实体引用的扩展，都应确定切图时在哪里清理和重建。

### 一个客户端什么时候真正进入比赛

```mermaid
sequenceDiagram
    participant A as 客户端
    participant E as 服务器引擎
    participant G as 游戏逻辑
    participant W as 玩家与世界
    A->>E: 建立连接与交换版本信息
    E-->>A: 地图名称和校验信息
    opt 本地没有对应地图
        A->>E: 请求地图数据
        E-->>A: 返回地图分块
    end
    A->>E: 地图准备完成 READY
    E-->>A: 连接已就绪
    E->>G: OnClientConnected
    A->>G: 发送玩家初始信息
    G-->>A: 调参与 ReadyToEnter
    A->>E: ENTERGAME
    E->>G: 检查游戏侧就绪并进入
    G->>W: 建立玩家入场与生成流程
    E-->>A: 按连接发送后续快照
```

上图简化了认证、重入和协议兼容细节。引擎[发出连接就绪通知](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L2180) 后，会继续[建立游戏侧玩家上下文](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L2190)。此时玩家尚不能直接参与比赛。

- **地图就绪。** 客户端在 [地图切换](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L1748) 和 [数据接收](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L1836) 路径中处理所需地图。两端解释相同坐标和地形是本地预测的前提。
- **游戏信息就绪。** [OnClientConnected](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1829) 处理新的玩家上下文。服务器处理 [初始玩家信息](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L3060) 后下发调参和进入许可。
- **引擎进入游戏。** [OnNetMsgEnterGame](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L2194) 会检查连接阶段及游戏侧是否准备好，再切换到 `STATE_INGAME`，走正常入场或重入分支。
- **角色可参与模拟。** [OnClientEnter](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1749) 与 [Respawn](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L723) 还涉及角色生成。旁观玩家也可以拥有有效连接和世界视图，因此“已连接”“已入场”“拥有可控制角色”应分别判断。

## 模拟主循环

### 50 个模拟步和 25 次快照是什么关系

[协议常量](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/protocol.h#L81) 将 `SERVER_TICK_SPEED` 设为 50，模拟步长为 1/50 秒，即 20 毫秒。[全局快照条件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1029) 在默认关闭高带宽模式时选择偶数 Tick。若服务器稳定按步运行，正常连接通常每秒有 25 次全局快照机会。

| 节奏 | 常规情况下 | 条件和例外 |
| --- | --- | --- |
| 服务端模拟 | 每 20 毫秒推进一个 Tick | 主循环落后时可能连续补算多步 |
| 全局快照 | 默认每两个 Tick 一次 | [高带宽选项](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L474) 可改变频率，补算也影响发出次数 |
| 客户端输入 | 由预测步、输入变化和周期发送条件共同决定 | 持续按住方向不要求每一渲染帧都发同一条输入 |
| 渲染 | 按设备实际帧率显示 | 即使每秒画 144 帧，竞速时间也仍依赖服务端 Tick |

```mermaid
flowchart TD
    Clock["读取本轮参考时间"] --> Due{"下一个模拟步已到期？"}
    Due -->|是| Select["按下一 Tick 选择各玩家输入"]
    Select --> Early["提前处理输入"]
    Early --> Inc["推进当前 Tick"]
    Inc --> Apply["应用本步输入并调用 OnTick"]
    Apply --> Due
    Due -->|否| Has{"本轮是否推进过？"}
    Has -->|是| Snap["调用一次 DoSnapshot"]
    Has -->|否| IO["处理网络及其他工作"]
    Snap --> IO
    IO --> Clock
```

### 主循环伪代码

下面概括 [固定步循环](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3590) 与 [快照调用点](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3629)，省略关闭检查、调试、管理命令和平台差异。

```text
记录本轮参考时间
本轮推进步数 = 0
当参考时间已经超过下一 Tick 的起点
    为每个已入场玩家寻找目标 Tick 匹配的输入
    先执行提前输入回调
    当前 Tick 加一
    对每个已入场玩家应用本步输入
    推进游戏上下文
    本轮推进步数加一
如果本轮推进步数大于零
    尝试为当前 Tick 构造快照
继续处理网络与其他循环任务
```

假设刚完成 Tick 100，相对它的起点已经过去 65 毫秒。下三步起点分别位于 20、40、60 毫秒，当前循环可以补算 101、102、103。退出补算循环后只调用一次 `DoSnapshot`，此时当前步是 103。对于默认全局快照策略下的普通连接，这一轮可能没有新快照发出。中间的 102 确实模拟过，但不会仅因它是偶数就补发一份历史画面。

这解释了为什么排查服务器卡顿时，既要记录每步耗时，也要记录每轮补算次数和客户端真正收到快照的间隔。

### 一步内部还有哪些阶段

| 位置 | 本步的工作 | 为什么顺序重要 |
| --- | --- | --- |
| [世界更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1235) | 更新世界调参，驱动实体，再更新玩家映射 | 实体看到的是本次世界推进时有效的参数 |
| [实体 Tick 和 TickDeferred](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gameworld.cpp#L246) | 按类型遍历实体，再执行延后处理，暂停时走单独路径，之后清理移除项 | 前一阶段形成的速度与相互影响会在后面的移动阶段体现 |
| [模式控制器](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/ddnet.cpp#L226) | 基础控制器更新，处理队伍存档结果，再更新队伍 | 数据库结果回到游戏执行阶段才影响当前队伍 |
| [玩家更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1261) | 对各玩家调用 `Tick`、`PostTick`，后续再统一调用 `PostPostTick` | 逐人完成的工作和所有玩家处理后的工作有不同边界 |

## 输入与消息通道

### 一份输入携带哪些信息

[PlayerInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py#L113) 描述方向、目标、跳跃、牵引和玩家标记等。它表达控制状态。[CClient::SendInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L350) 还在协议层写入最近确认的游戏 Tick、预测目标 Tick 和输入长度。三个数字分别服务于差量同步、调度和数据解释。

| 字段或记录 | 用途 | 容易混淆的地方 |
| --- | --- | --- |
| 上次确认的快照 Tick | 告诉服务器可尝试用哪份历史作为差量基准 | 它指向已恢复的状态，无法单独证明某次按键获准 |
| 目标 Tick | 希望服务器在哪个模拟步应用输入 | 由客户端估计，抵达时可能已过期 |
| 输入数据 | 指明本步控制意图 | 需要结合上一状态、当前地图和队伍规则解释 |
| 本地发送时刻与预测时刻 | 帮助客户端根据反馈调整预测时钟 | 它们是本地历史记录，并非全部原样发到网络上 |

[控制组件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/controls.cpp#L373) 检查方向、跳跃等变化，并有按时间触发的发送条件。保持相同状态时仍有刷新机会。[GetInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L415) 在 200 个历史槽位里查找不晚于目标 Tick 的最近有效输入。槽位记录的是输入样本，不能将 200 个槽位直接换算成固定四秒历史。

### 同一条输入经过三个不同的入口

| 阶段 | 调用路径 | 具体工作 |
| --- | --- | --- |
| 收到包 | [引擎记录后调用 OnClientDirectInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L2026) → [CPlayer::OnDirectInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L652) | 更新玩家标志、活动信息和适用的视点状态 |
| 推进 Tick 之前 | [OnClientPredictedEarlyInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1626) → [CPlayer::OnPredictedEarlyInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L678) | 缓存或沿用输入，按上下文处理角色生成、聊天状态，并在符合条件时转到角色的 `OnDirectInput` |
| 推进 Tick 之后、世界更新之前 | [OnClientPredictedInput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1607) → [玩家](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L634) → [角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L739) | 把本步适用的输入写入角色，供后面的运动更新读取 |

这里的 `PredictedInput` 出现在**服务器**函数名里。它与客户端本地重演属于不同环节。判断实际行为时要看执行对象和调用时机。尤其别把玩家的 `OnDirectInput` 与角色的同名函数视为同一次调用。

### 输入迟到、缺失或提前时

- **迟到。** 假设当前已完成 500，收到目标为 498 的输入。[目标调整](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1958) 将它安排到不早于 501 的位置。该处理路径不会倒回 498 再改写已经完成的世界。
- **当前没有新输入。** [提前输入回调](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1630) 和 [正常输入回调](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1611) 都会区分“从未收到输入”和“本步没有新样本”。已有记录时可沿用此前输入。
- **提前送达。** [输入时间反馈](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1945) 对符合条件的目标计算剩余毫秒数，并通过 `NETMSG_INPUTTIMING` 返回。客户端 [处理反馈](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L2115) 时可结合本地历史调整预测时间。

持续按住右移时，沿用旧输入能保持运动连续。松开按键的输入若延迟，服务器也可能多移动一步。客户端下一次据权威状态重演时，误差就可能表现为位置调整。

### 为什么不用相同交付策略处理所有消息

DDNet 的 [网络基础](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/base/net.cpp) 与 [连接实现](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/network_conn.cpp) 支持在 UDP 上处理分块、确认和重发。协议中的可靠消息、游戏快照确认和玩法完成是三层不同的确认。

| 信息 | 实现依据 | 应如何解释 |
| --- | --- | --- |
| 建连、准备与关键控制消息 | [客户端 Ready 路径](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L270) 与 [连接队列](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/network_conn.cpp#L197) | 连接层可对标记为 `VITAL` 的数据维护交付与重发 |
| 输入更新 | [输入发送](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L371) 和 [服务器接收](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1897) | 输入带目标步，服务端有明确的过期处理 |
| 世界状态 | [快照发送](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1125) 与 [输入中的快照确认](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1933) | 可根据还存在的已确认基准构造更新 |
| 完赛与存档 | [成绩请求](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/score.cpp#L177) 和 [存档结果](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1147) | 要检查规则是否成立、后台是否成功以及结果能否应用 |

## 共享角色模拟

### 两端真正共用的部分

| 能力 | 源码位置 | 双方需要对齐什么 |
| --- | --- | --- |
| 运动输入与速度更新 | [CCharacterCore::Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L195) | 上一状态、输入、地面条件、重力与移动参数 |
| 角色之间的影响 | [核心延后逻辑](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L465) | 相关角色是否存在、队伍交互条件和处理次序 |
| 位移与地形 | [Move](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L538) 和 [MoveBox](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/collision.cpp#L528) | 地图、碰撞范围、当前速度和移动限制 |
| 状态表示 | [Write](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L617)、[Read](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L636)、[Quantize](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L710) | 把相应字段约束到相同的离散精度 |
| 外层角色行为 | [服务器角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L838) 与 [预测角色](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/entities/character.cpp#L623) | 两份封装要在相容的条件和阶段调用同一核心，服务端额外承担完整比赛规则 |

判断共享程度时，最有用的检查是把双端的 `PreTick`、`Tick`、`TickDeferred` 并排放置。两端都能找到 `m_Core.Tick`、`m_Core.Move` 和 `m_Core.Quantize`。同时，两端仍拥有各自的角色类、世界类和外围判断。修改共享核心可以影响两端，修改外围某一份实现则需要单独检查另一份。

### 一次跳跃的内部步骤

```mermaid
flowchart TD
    In["本步输入与前一状态"] --> Ground["查询是否接地并更新重力"]
    Ground --> Check{"请求跳跃且允许触发？"}
    Check -->|接地并满足条件| G["设置地面跳跃速度"]
    Check -->|空中且仍有机会| A["设置空中跳跃速度"]
    Check -->|不满足| Keep["保留其他运动结果"]
    G --> Interact["结合角色之间的影响"]
    A --> Interact
    Keep --> Interact
    Interact --> Move["按地图碰撞推进位置"]
    Move --> Quant["按网络表示量化状态"]
    Quant --> Next["下一步的起始状态"]
```

[核心代码](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L201) 先查询地面，读取对应的控制速度、加速度和摩擦参数。[跳跃分支](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L233) 同时参考输入、`m_Jumped` 标志和允许的跳跃次数等。按住按键并不代表每步重新触发一次起跳。若恢复预测时只还原位置和速度，漏掉跳跃标志，下一步就可能错误地多跳一次或少跳一次。

### 为什么更新速度和提交位置需要分阶段

甲和乙互相影响时，若先让甲完成全部移动，再用甲的新位置和乙的旧位置计算乙，交换遍历顺序就可能改变结果。DDNet 把部分交互计算和移动分开。[世界更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gameworld.cpp#L254) 对特定配置下的角色先执行 `PreTick`，随后进入实体 `Tick`，之后再遍历 `TickDeferred`。

注意两处同名函数。[角色核心的 TickDeferred](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L465) 包含角色间的影响。[服务端角色实体的 TickDeferred](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L885) 还要做移动、量化和状态推算。两者属于不同对象。该设计也没有消除所有次序影响，所以保存和恢复时还能看到角色强弱顺序的处理。

### 为什么每一步都要量化

[Quantize](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L710) 将角色核心写入网络对象，再读回来。[字段转换](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L617) 中，坐标按整数表示，速度放大 256 倍后取整，读取时再除以 256。

假设本步水平速度为 1.234，写入值为 `round(1.234 × 256) = 316`，读回得到 `316 / 256 = 1.234375`。若一端保留未经量化的浮点值，另一端从网络还原后继续运算，多步之后可能在接触平台边缘时得到不同结论。量化减少了这种差异，但无法弥补错误的地图参数、缺失的队友输入或不同的处理顺序。

## 地图与关卡规则

### 一张地图如何变成可运行的逻辑

| 层次 | 主要入口 | 承担的工作 |
| --- | --- | --- |
| 文件与数据项 | [数据文件读取](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/datafile.cpp) 和 [引擎地图](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/map.cpp) | 读取地图中的图层、数据项和资源 |
| 语义分类 | [CLayers::Init](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/layers.cpp#L14) 和 [地图类型定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/mapitems.h) | 找到游戏层、前景、传送、速度、开关和调参等数据 |
| 空间查询 | [CCollision::Init](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/collision.cpp#L51) | 建立角色运动及玩法需要的查询 |
| 角色解释 | [HandleTiles](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L1667) 与 [调参区域处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L2156) | 确认当前角色受到哪些条件影响 |
| 比赛语义 | [DDNet 模式处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/ddnet.cpp#L36) | 把起点、终点等区域转换为队伍状态变化 |
| 表现 | [地图绘制组件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/maplayers.cpp) 和 [地图资源](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/mapimages.cpp) | 把关卡内容呈现给当前观察者 |

### 角色一步跨过终点怎么办

只检查当前位置，可能漏掉前后两个采样位置之间的薄触发区。[角色处理路径](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L2358) 区分当前点处理和沿上一次位置到当前位置的路径查询，调用 [GetMapIndices](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/collision.cpp#L923)，再依次处理相关索引。如果角色已失效，后续处理也需要停止。

这个设计把“是否经过某个区域”和“经过后做什么”拆开。前者属于空间查询，后者属于角色和模式规则。对有加速、传送和狭窄机关的关卡，这个区分尤其重要。

### 为什么地图一样仍然可能预测错

一段平台的几何形状不变，某个调参区却可以改变运动条件。服务器通过 [区域调参发送逻辑](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1122) 告诉客户端当前规则。还要考虑双方是否使用相同的当前区域、队伍开关和兼容行为。旧地图的特殊兼容处理可参考 [mapbugs.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/mapbugs.cpp)。

例如设计一个“经过开关后一段时间内开放的门”，需要定义门的位置和编号、触发条件、按队伍保存的状态、到期时间、客户端知道变化的时刻，以及保存时怎样记录剩余时长。仅在客户端将门画成打开，无法让服务端碰撞和重新加载后的状态自动一致。

## 可见范围与快照

### 从同一个世界生成不同的视图

[DoSnapshot](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1048) 针对已入场连接分别构造快照。游戏侧的 [OnSnap](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4680) 依次收集控制器、玩家、世界实体和适用的事件。某个角色是否对当前接收者存在，还需要经过 [CanSnapCharacter](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L1238) 与相应的范围判断。

```mermaid
flowchart TD
    W["权威世界的一次更新"] --> D["确定本轮快照条件"]
    D --> A["接收者甲的对象筛选"]
    D --> B["接收者乙的对象筛选"]
    A --> SA["甲的当前完整视图"]
    B --> SB["乙的当前完整视图"]
    HA["甲上次确认的视图"] --> DA["相对甲的基准编码"]
    HB["乙上次确认的视图"] --> DB["相对乙的基准编码"]
    SA --> DA
    SB --> DB
    DA --> PA["发给甲"]
    DB --> PB["发给乙"]
```

同一角色可以在甲的快照中存在，在乙的快照中被裁剪。乙的客户端看到对象从快照里消失，也可能只是它离开了观察范围。是否在服务器世界中真正销毁，要看实体生命周期。

| 接收条件 | 本版本中的典型选择 | 设计原因 |
| --- | --- | --- |
| 尚未入场 | 跳过该连接 | 地图与玩家上下文还未就绪 |
| `SNAPRATE_INIT` | [仅在能被 10 整除的 Tick 继续](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1060) | 控制初始阶段的快照发送量 |
| 正常有基准 | 默认按全局快照节奏，也有特定观战例外 | 平衡更新频率和带宽 |
| `SNAPRATE_RECOVER` | [仅在能被 TickSpeed 整除的 Tick 继续](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1056) | 避免基准缺失时反复密集发送较大的状态 |

这些条件描述发送机会。循环是否刚补算过多步、连接状态和最终快照大小，都会影响实际到达节奏。

### 持续状态与瞬时事件

角色位置需要在最新快照中能够恢复。某次短暂的声音或视觉反馈则只应在相应时机播放。[全局快照事件收集](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4708) 与 [OnPostGlobalSnap](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4715) 展示了这种差异。事件在全局快照阶段采集，完成后清理。不能只靠一次临时事件表达必须长期成立的状态，例如角色是否仍被冻结、队伍是否已经完赛。

## 差量编码与丢包恢复

### 三层不同的历史

| 历史 | 保存在哪里 | 它解决的问题 |
| --- | --- | --- |
| 连接已确认的完整快照 | 服务器每个连接的历史和客户端快照存储 | 当前视图相对哪一份状态只发变化 |
| 角色的推算基准 | 角色发送核心、推算核心和对应 Tick | 角色沿可推算轨迹运动时，能否继续使用同一份起始描述 |
| 本地输入和预测世界 | 客户端输入历史、基准世界与预测副本 | 新状态到达后，如何把玩家已做出的操作重新算到当前预测时刻 |

### 发送端怎么编码

1. [构造当前快照](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1068)，得到该接收者本次应有的完整视图。
2. [清理并保存历史](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1085)。清理条件使用最近确认 Tick 和当前 Tick 减三秒步数中的较大者。三秒是这条路径中的保留上限依据，不表示始终保留整整三秒的每一份快照。
3. [查找上次确认的快照](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1097)。可用时作为差量基准，找不到时可以从空快照构造，正常速率的连接还可能进入恢复状态。
4. [CreateDelta](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/snapshot.cpp#L298) 按对象键比较两个视图。旧视图有而新视图没有的对象列入删除项，已有对象比较字段变化，新对象携带恢复所需的数据。
5. [变长整数压缩与分片](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1125) 后，根据结果发送单片、多片或空差量。分片大小与整份快照大小有不同的约束。

| 报文 | 用途 | 需要注意 |
| --- | --- | --- |
| [SNAPSINGLE](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1147) | 压缩后的差量可装进一个快照片段 | 包中携带当前步和相对基准的步差 |
| [SNAP](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1160) | 一份差量需要多个片段 | 客户端需要知道总片数和片号 |
| [SNAPEMPTY](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1173) | 相对基准没有要传的差量数据 | 时间仍可推进，世界中依然可以有大量对象 |

以 [MAX_SNAPSHOT_PACKSIZE = 900](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/protocol.h#L107) 为例，假设压缩后的差量为 2,050 字节，则需要 3 片，分别装 900、900 和 250 字节。这里只计算差量载荷，协议封装另计。若客户端只收到其中两片，就不能把不完整状态交给游戏逻辑。

### 甲少收了一份快照会怎样

| Tick | 服务端与网络 | 甲客户端 |
| --- | --- | --- |
| 100 | 发送状态，之后收到甲确认 100 | 已完整恢复 100 |
| 102 | 基于 100 发送，途中丢失 | 仍然只确认 100 |
| 104 | 假设服务器最新确认依然是 100，则可直接基于 100 编码 | 以 100 为基准恢复 104，无需先得到 102 |
| 106 | 如果 104 的确认已经返回，服务器可以改用 104 | 根据报文携带的步差计算实际基准 |

关键区别就在于服务器参考的是客户端确认过的历史，未必是上一份发出的包。若 104 明确要求以 100 为基准，而客户端已没有 100，就要走另一条恢复路径。

```mermaid
flowchart TD
    Parts["接收并收齐同一 Tick 的片段"] --> Base{"基准是否可用或指定空基准？"}
    Base -->|否| Ask["确认值置为负一并重新发输入"]
    Ask --> Recover["服务器可改从空基准发送"]
    Base -->|是| Unpack["解压并恢复快照对象"]
    Unpack --> OK{"恢复与适用的校验通过？"}
    OK -->|否| Drop["放弃异常快照并按条件重同步"]
    OK -->|是| Store["保存可用快照"]
    Store --> Ack["随后输入携带新确认"]
```

客户端依次进行 [片段收集](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L2175)、[查找基准](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L2203)、[恢复差量](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/snapshot.cpp#L513) 和 [结果校验](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L2252)。基准缺失时会把确认置为 -1，并调用 `SendInput`。成功处理后 [更新确认 Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/client/client.cpp#L2389)。

源码把完整性检查函数命名为 [Crc](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/snapshot.cpp#L108)，这个版本具体实现为累加快照项目的整数数据。做协议工具或跨语言兼容测试时，应以真实算法为准，不能仅凭函数名假定某个标准 CRC 算法。

### 角色运动推算还能省掉什么

[服务器角色的延后更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L890) 会推进一份 `m_ReckoningCore`，并将其与真实 `m_Core` 的网络表示比较。发生重置、距离上次基准超过对应时间限制，或两者不一致时，[刷新发送核心和基准 Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L981)。[角色快照](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/entities/character.cpp#L1122) 会根据条件选择当前核心或此前的发送核心。

客户端 [OnNewSnapshot 中的 Evolve](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L1694) 可以将这种带起始 Tick 的角色描述推进到目标快照时刻。比如某个角色按相同规律连续运动，服务器就有机会维持一段时间不变的发送字段，让差量编码少传重复变化。中途受队友影响、推算不再一致时，才需要新的描述。这里的推进目标是解释快照所代表的那一步，下面的输入预测还要继续计算后面的步骤。

## 客户端预测与校正

### 为什么客户端要维护多个世界

| 数据结构 | 代表的时间与用途 |
| --- | --- |
| `m_Snap` | 游戏客户端解释后的快照数据，包含角色和玩家等对象的前后状态 |
| `m_GameWorld` | 客户端用快照和本地历史维护的预测基准世界，保留可模拟的上下文 |
| `m_PredictedWorld` | 从基准世界复制后，应用输入并向预测目标推进的副本 |
| `m_PrevPredictedWorld` 与前后角色状态 | 为相邻预测状态、表现和进一步处理提供依据 |
| `m_RenderPos` 等 | 最后交给画面使用的位置，可来自快照插值、预测插值或平滑路径 |

客户端的 `m_GameWorld` 只拥有目前可以恢复和模拟的内容。它与服务器完整世界存在信息差。当前可见的队友、已知的机关和暂时没有收到的远端输入，都会影响后续预测。

```mermaid
flowchart TD
    Net["已恢复的服务端快照"] --> Parse["OnNewSnapshot 解释网络对象"]
    Parse --> Base["更新客户端基准世界"]
    History["本地历史输入"] --> Base
    Base --> Copy["复制为预测世界"]
    Copy --> Loop{"还没到预测目标？"}
    Loop -->|是| Input["读出这一 Tick 的输入"]
    History --> Input
    Others["可用的队友提前输入"] --> Input
    Input --> Step["推进预测实体和角色核心"]
    Step --> Loop
    Loop -->|否| Render["选择显示状态并插值"]
    Parse -->|不预测的对象| Render
```

### 新状态到达后，怎样重演输入

1. [OnNewSnapshot](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L1692) 解释对象，处理上一份和当前角色状态，随后进入 [UpdatePrediction](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3489)。
2. 当本地角色存在且时间差等条件合适时，[先把旧基准推进到当前游戏 Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3549)。接着用 [NetObjBegin、NetObjAdd、NetObjEnd](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3602) 把收到的网络对象与基准世界对齐。对象恢复的实现可对照 [预测世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/gameworld.cpp#L440)。
3. [OnPredict](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2580) 在需要预测的路径中，把基准世界 [复制到预测副本](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2615)。[CopyWorld](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/prediction/gameworld.cpp#L716) 说明这里涉及实体、世界配置和关系，不能只复制一个二维坐标。
4. [重演循环](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2644) 从游戏 Tick 加一开始，逐步走到预测 Tick。每步读取历史输入，处理适用的提前输入，再 [推进预测世界](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2689)。
5. [UpdateRenderedCharacters](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3764) 按角色类型、预测设置和队伍关系选择最后的显示状态。

### 算一遍位置纠正

假设客户端手中最新权威依据为 Tick 100，已经预测到 104。为了算清楚差异，下表只保留水平位置并给出假想数值，省略垂直速度和实际碰撞。

| Tick | 原先的本地推算 | 收到 102 后的结果 | 发生了什么 |
| --- | --- | --- | --- |
| 100 | 0 | 0 | 共同起点 |
| 101 | 4 | 已由后续权威结果覆盖 | 甲开始移动 |
| 102 | 8 | 6 | 队友影响改变了位置和速度 |
| 103 | 12 | 9 | 从修正后的状态重演第 103 步 |
| 104 | 16 | 12 | 重演第 104 步，得到新的当前结果 |

此刻要比较的是旧预测 104 的位置 16 和新预测 104 的位置 12。若直接把 102 的位置 6 当成当前显示目标，就把网络滞后与真实模拟误差混在了一起。重演的价值在于先把两个结果放到相同的时间点。是否平滑展示这 4 个单位的变化，则由表现层决定。

### 预测重演时怎样避免重复副作用

相同的第 103 步可能被预测多次。运动数据需要重新计算，但同一声音不该重复播放，成绩也不能由客户端预测提交。[HandlePredictedEvents](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3821) 对预测事件检查处理标志、事件 Tick 和过期条件。设计自己的预测系统时，可将输出分成可反复计算的状态、允许提前表现的事件、只能由服务器提交的结果。

## 队友提前输入与画面平滑

### 甲为什么还需要知道乙的动作

两个人互相牵引时，即使甲的输入一个不差，只要不知道乙刚刚起跳，甲就可能算错自己的运动。DDNet 提供了提前转发部分输入的路径，源码中使用 `PreInput`。它增加可用于预测的信息，同时保留服务器对最终状态的决定权。

```mermaid
sequenceDiagram
    participant A as 客户端甲
    participant S as 服务端
    participant B as 客户端乙
    B->>S: 提交乙的目标 Tick 与输入
    S->>S: 记录输入并筛选可能的接收者
    opt 满足提前输入发送条件
        S-->>A: 乙的部分输入和目标 Tick
        A->>A: 将乙的动作加入本地预测
    end
    S->>S: 权威世界执行该步
    S-->>A: 后续快照中的真实状态
    S-->>B: 对乙可见的真实状态
    A->>A: 对齐并按需重演
```

- 服务器在 [PreInput 发送路径](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1978) 检查开关、预算和输入变化等条件。[PreInputClients](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1544) 还考虑同队关系、旁观状态、版本和可见范围。
- 客户端在 [接收分支](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L1236) 记录数据。[ApplyPreInputs](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2540) 检查配置、当前角色和目标 Tick。数组位置取模只用于定位，还需要验证槽内记录对应当前 Tick。
- 提前输入可能缺失或来晚。服务器并不等待甲确认已经成功预测乙，后续快照仍是纠正依据。

### 同屏角色为什么可能使用不同时间

[角色显示选择](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3774) 先计算快照前后位置的插值。在允许预测、有对应预测角色，并且符合本地角色或其他角色预测条件时，再使用预测状态。部分路径还会调用 [GetSmoothPos](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3953)。

| 显示方式 | 需要什么数据 | 优点 | 容易出现的问题 |
| --- | --- | --- | --- |
| 快照插值 | 前后两份可用状态和游戏时间比例 | 对已经发生的运动表现平稳 | 显示通常落后于本地操作 |
| 本地预测插值 | 本地输入、前后预测状态和预测时间比例 | 按键后能较快响应 | 真实作用力未知时可能短暂偏离 |
| 其他角色预测 | 相关角色状态、可用输入和规则 | 近距离配合可更及时 | 队友突然改变方向时误差可能传递到本地 |
| 显示平滑 | 历史显示与新结果 | 减少突兀的位置变化 | 过度平滑会延迟呈现真实落点 |

举例来说，两个快照的位置分别是 20 和 28，当前游戏时间位于两者间的 25%，线性插值得到 22。若本地角色预测到下一处位置 32，这两个数属于不同的时间和显示路径。排查“我这边碰到了，朋友那边没碰到”时，应先把权威 Tick、预测 Tick 和渲染插值比例记下来。

## 双人起跳的完整路径

将前面各模块放回一个连续动作。假设甲在 Tick 501 起跳，乙也在这个时间段影响甲。这张表按数据依赖组织，各客户端收包和服务器计算之间的具体先后会受网络延迟影响。

| 阶段 | 甲客户端 | 权威服务器 | 乙客户端 |
| --- | --- | --- | --- |
| 输入 | 采集跳跃和方向，保留历史并发送 | 分别接收两人的目标 Tick 与输入 | 提交乙自己的控制状态 |
| 预测 | 按已知碰撞、角色与历史输入推进 | 可向符合条件的队友转发部分提前输入 | 依据自己已知的信息预测 |
| 模拟 | 先展示本地运动 | 处理该步输入、相互影响、位移和量化 | 可能已经看到甲开始移动 |
| 地图规则 | 可预测部分可见条件 | 处理经过的区域，决定冻结、机关和计时相关结果 | 同步到的条件可能与甲暂时不同 |
| 状态分发 | 等待可用于纠正的新状态 | 为两人分别过滤、构造和压缩快照 | 独立确认自己的快照 |
| 校正 | 恢复基准，重演后续输入，再选择显示位置 | 持续运行下一步 | 根据乙自己的输入与视图重演 |
| 到达终点 | 可以显示本地动作 | 决定两人是否都满足完赛要求 | 即使已经过线，也可能要等待甲 |

调试这条路径时，建议对齐同一个 Tick 的输入、起始核心状态、队伍碰撞条件、移动前速度、移动后位置和量化结果。如果第一个不同值出现在碰撞前，检查输入、参数与角色关系。如果所有模拟字段一致，只有屏幕位置不同，再排查插值与显示选择。

## 队伍与竞速计时

### 先区分三层队伍关系

| 层次 | 典型问题 | 源码入口 |
| --- | --- | --- |
| 玩家参与状态 | 玩家在场还是旁观？现在是否有活动角色？ | [玩家更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L186) 与 [模式中的队伍变更](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/ddnet.cpp#L233) |
| 角色交互规则 | 两名角色是否可相互碰撞、已有牵引是否能保持？ | [CanKeepHook 与 CanCollide](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/teamscore.cpp#L29) |
| 竞速队伍进度 | 队伍是否已经开始？哪些成员分别通过了起点、终点？ | [CGameTeams](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.h#L20) |

这几层不能合并为一个队伍编号。例如一般情况下，`CanCollide` 还会判断双方是否处于单独行动状态，`CanKeepHook` 有自己的判定。角色能否看到彼此也有另一套条件。新增一个让队友暂时独立完成的区域时，需要分别想清楚是否仍可见、是否仍相互作用、是否仍共用计时。

### 普通合作队伍如何从起点走到终点

下图只描述常规编号队伍的一次比赛。公共队伍、强制单人模式、练习、队伍锁和管理员相关分支，各有附加条件。

```mermaid
stateDiagram-v2
    state "组队待开始" as Open
    state "已共同计时" as Running
    state "本次已不能正常完赛" as Invalid
    state "比赛已完成" as Finished
    [*] --> Open
    Open --> Running: 成员触发有效起跑
    Running --> Running: 更新成员起点或终点记录
    Running --> Invalid: 满足未起跑成员离队条件
    Running --> Finished: 所需成员全部完成
    Invalid --> Open: 重新开始并重置
    Finished --> Open: 队伍重置后再次挑战
```

模式控制器先识别 [起点和终点区域](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamemodes/ddnet.cpp#L59)。[OnCharacterStart](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L85) 会处理不同模式。对符合条件的普通团队，[进入 STARTED 并设置共同起始 Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L149) 与“每个人是否实际触碰过起点”是两件事。后者由成员自己的标记记录。

[OnCharacterFinish](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L203) 对常规团队先看该成员是否已经实际开始，再标记该成员完成。[TeamFinished](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L584) 检查队伍阶段，并遍历属于该队的成员。只有条件满足后，[CheckTeamFinished](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L328) 才继续计算时间与处理结算。

### 两个人分开过线，用谁的时间

假设无中途保存、暂停、时间修正或其他特殊规则，甲乙始终在同一个常规合作队伍。

| 服务端 Tick | 新发生的事实 | 起点记录 | 终点记录 | 结果 |
| --- | --- | --- | --- | --- |
| 1,000 | 甲先触发起跑 | 甲 | 无 | 队伍开始计时，起始 Tick 为 1,000 |
| 1,025 | 乙也经过起点 | 甲、乙 | 无 | 乙获得本次参赛过程所需的起点记录 |
| 2,150 | 甲先到终点 | 甲、乙 | 甲 | 甲已完成，队伍等待乙 |
| 2,300 | 乙到达终点 | 甲、乙 | 甲、乙 | 全队满足条件，计算共同用时 |

算式为 `(2300 − 1000) / 50 = 26 秒`。结果既没有把两人的时间相加，也不会选甲到达终点时的 23 秒。判断时钟使用的是符合条件的共同开始到队伍完成时经过的模拟步。

**为什么还要记录每个人是否碰过起点？** 如果只保存“队伍现在有哪些人”，某人中途离队就可能让剩余成员突然满足完成条件。[头文件中的设计说明](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.h#L22) 和 [离队状态转换](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1382) 展示了对这种情况的处理。在相应条件下，未实际起跑的成员离开会让队伍进入 `STARTED_UNFINISHABLE`，避免把成员变化误当成正常完赛。

## 完赛与成绩持久化

### 三种成功要分别看

```mermaid
flowchart TD
    Finish["检测到终点"] --> Mark["检查成员起跑并更新完成记录"]
    Mark --> All{"队伍已全部完成？"}
    All -->|否| Wait["继续等待其他成员"]
    All -->|是| Time["计算共同用时"]
    Time --> Practice{"练习模式？"}
    Practice -->|是| PracticeEnd["完成练习路径并返回"]
    Practice -->|否| Player["成员个人完成流程"]
    Practice -->|否| Team["团队完成流程"]
    Player --> Eligible["检查记录资格和保存策略"]
    Team --> Size["检查团队规模与成员资格"]
    Eligible --> Pool["异步写入任务"]
    Size --> Pool
    Pool --> DB[("成绩数据库")]
```

图中个人和团队分支表达责任分工。实际 [普通完赛代码](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L383) 先逐个执行个人完成逻辑，再改变队伍状态并调用团队完成逻辑。

| 成功层次 | 判断依据 | 仍然不能确定的事 |
| --- | --- | --- |
| 比赛规则成立 | 所需成员已完成，共同时间有效 | 是否属于练习，以及成绩是否具备写入资格 |
| 允许提交成绩 | 个人保存策略、团队人数、成员资格等通过 | 数据库是否已经写入成功 |
| 持久化完成 | 具体后台任务的执行结果与可查询记录 | 玩家是否已经收到所有提示、外部榜单是否已刷新 |

[练习分支](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L359) 在普通保存流程前返回。个人记录还涉及 [是否保存较差成绩等策略](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L897)。[团队完成路径](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L805) 检查最低人数，[SaveTeamScore](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/score.cpp#L202) 还会检查成员资格，随后提交任务。服务器端的 [个人成绩处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L552) 与 [队伍成绩处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L711) 是两条可独立阅读的路径。

### 为什么数据库要离开模拟循环

如果一次写入花费 80 毫秒，而游戏线程同步等待，就已占用四个 20 毫秒的模拟步预算。[CDbConnectionPool::ExecuteWrite](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L155) 接受写入任务，[后台工作逻辑](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L284) 执行数据库操作并 [发布完成与成功标志](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L412)。

异步化改变了等待的位置，同时要求调用者维护“已提交但尚无结果”的状态。可以在 [CPlayer 的结果消费](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/player.cpp#L190) 与 [队伍任务检查](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1147) 看到不同业务的处理方式。若结果来自上一个角色或上一次比赛，设计新增功能时应当用业务身份与当前状态核对，避免把迟到提示发给新的会话。

## 队伍存档与读档

### 为什么需要专门的存档对象

一份给乙看的网络快照可能裁剪掉远处角色和不可见状态，而且快照会为了传输做压缩或运动推算。队伍读档却要在另一个时刻恢复可继续进行的比赛。两者的数据选择因此不同。

| 状态 | 保存内容与意义 | 源码 |
| --- | --- | --- |
| 成员身份 | 记录玩家名称与当时的角色关联，载入时重做对应 | [CSaveTee::Save](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L22) · [MatchPlayers](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L934) |
| 角色运动 | 保存位置、速度、跳跃标志、相关牵引状态等 | [核心字段](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L116) |
| 关卡上下文 | 保存区域、前一位置、检查点等 | [地图相关字段](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L82) |
| 比赛时间 | 从旧时间轴中提取已用 Tick，在新服务器当前时刻重建起始点 | [记录时间](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L85) · [恢复时间](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L199) |
| 队伍和机关 | 保存队伍阶段、各成员及对应开关的状态、时间和类型 | [团队序列化前的采集](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L600) |
| 加载所需格式 | 将成员和开关数据编码成可储存内容，并支持解析 | [GetString](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L745) · [FromString](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L777) |

### 跨时间轴怎样保持剩余时间

假设甲乙在旧服务器的 Tick 1,000 起跑，Tick 1,600 保存。忽略配置惩罚时，已有用时是 600 Tick，即 12 秒。如果恢复时新服务器已运行到 Tick 9,000，则恢复后的起始步为 `9000 − 600 = 8400`。直接保留旧起始 Tick 会把两台服务器的运行时间差错误算进成绩。

[保存实现](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L90) 在满足条件时还会加入 [配置的额外时间](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L588)。例如若该路径启用 60 秒惩罚，保存的用时会增加 3,000 Tick。所以上述 12 秒用于演示时间换算，不能拿来断言真实服务器恢复后一定显示 12 秒。

机关也需要重建时间。若某个开关在旧 Tick 1,750 到期，保存时刻为 1,600，[保存的相对差](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L643) 是 -150。新世界在 9,000 加载后，[重建到期 Tick](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L716) 得到 `9000 − (−150) = 9150`，仍保留约 3 秒。这是把同一场挑战迁移到新时间轴时比位置更容易漏掉的状态。

### 保存时先冻结哪份事实

```mermaid
sequenceDiagram
    participant P as 申请人
    participant G as 游戏与队伍
    participant Q as 数据库工作线程
    participant D as 存档库
    P->>G: 请求保存本次队伍
    G->>G: 检查资格并提取成员与开关状态
    G->>G: 标记任务进行中并结束当前活动角色流程
    G-->>P: 返回待处理状态
    G->>Q: 交付已提取的存档数据
    Q->>D: 尝试写入存档
    D-->>Q: 写入结果
    Q-->>G: 发布完成状态
    alt 正常保存成功
        G->>G: 完成存档处理并重置已保存队伍
    else 保存明确失败
        G->>G: 尝试从保留的队伍副本恢复
    end
```

[SaveTeam](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/score.cpp#L321) 先检查频率、已有任务、练习状态等。随后创建带保存标识的结果对象，调用 [CSaveTeam::Save](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L582) 提取队伍数据。成功生成副本后，[进入待处理流程并安排写入](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/score.cpp#L343)。数据库线程使用已提取的数据，游戏线程无需在等待期间保持旧角色一直运行。

观察 [ProcessSaveTeam](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1193) 可以发现，结果还区分普通成功、警告、备用文件和明确失败。明确失败时，[尝试从保留副本恢复](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1226)。因此“已发送待处理信息”“正常数据库写入成功”“通过备用路径保留记录”要分别报告。

### 读档为什么通过写入队列

[LoadTeam](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/score.cpp#L368) 要求队伍处于可载入阶段，排除冲突的存档任务、练习状态等，再把申请及当前成员信息交给后台。它最终调用 `ExecuteWrite`，因为成功载入还会消耗一份存档。

```mermaid
flowchart TD
    Q["按存档码、地图等条件查找"] --> Read["解析存档与保存标识"]
    Read --> Match{"申请人、等候时间和成员匹配？"}
    Match -->|否| Reject["返回失败，不恢复队伍"]
    Match -->|是| Del["按条件删除目标记录"]
    Del --> One{"恰好删除一行？"}
    One -->|否| Lost["本次不能取得存档"]
    One -->|是| Ready["后台报告读取成功"]
    Ready --> Apply["游戏线程重新对应成员并恢复状态"]
    Apply --> Valid{"恢复结果有效？"}
    Valid -->|是| Continue["继续挑战"]
    Valid -->|否| Invalid["进入无效状态处理"]
```

- [查找和解析](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L1857) 后，工作逻辑核对申请人、等待时间和 [成员匹配](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L1930)。这里实际按姓名与当前成员列表建立对应关系，不应假设存档永久绑定某个网络槽位。
- [条件删除](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L1938) 使用存档码、地图和保存标识等条件，兼容旧记录。[删除行数检查](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L1961) 要求恰好一行。两个请求即使都曾经读到同一份数据，也不能都靠此前的查询结果宣告成功。
- 后台状态返回后，[游戏线程尝试应用](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1249)。成员变化或无效角色仍可能影响恢复。源码在同一位置还区分正常读档与失败恢复时如何处理角色顺序。

这里暴露了一个重要的故障边界。数据库中消耗记录和内存中恢复队伍发生在不同阶段。删除成功后若进程立即中止，单凭删除行数无法证明队伍已完整恢复。对要求更高的独立实现，可以给记录加入可核对的领取状态、恢复凭据与完成记录，再设计中断后的重试策略。这是进一步设计建议。

## 断线与恢复

| 发生了什么 | 可依赖的主要依据 | 需要重新确认的状态 |
| --- | --- | --- |
| 少了一份快照 | 当前连接的历史与上次确认 | 下一份消息要求的基准能否找到 |
| 本地预测偏差 | 最新能解释的权威视图与输入历史 | 角色运动、队友动作、开关和调参 |
| 网络超时但原游戏仍运行 | 服务器是否仍保有可恢复的连接与玩家状态 | 能否按超时保护路径重新关联 |
| 完全退出后换时段继续 | 有效的队伍存档及符合条件的成员 | 重新对应当前队伍、恢复计时与角色关系 |
| 服务器进程终止 | 已经写入的成绩、存档、可用的记录文件 | 原内存世界、未完成的操作和未持久化进度不能自动恢复 |

[超时保护命令入口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/ddracechat.cpp#L529)、[引擎的 SetTimedOut](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L4983) 和普通 [OnClientDrop](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1884) 对应不同情形。[OnClientRejoin](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L5503) 还会重新安排玩家映射、设置和调参信息。短时超时重接依赖原进程仍保留相应上下文，不能据此推断无存档时也支持跨进程续玩。

## 回放与运行记录

同一场挑战可以有多份记录。选择记录前，先确定以后需要回答什么问题。

| 记录 | 主要用途 | 不能仅靠它推出什么 |
| --- | --- | --- |
| [网络快照](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/snapshot.cpp) | 恢复一个接收者所需的当前视图 | 服务器所有内部对象和队伍续玩信息 |
| [Demo](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/demo.cpp#L312) | 用录制的快照及 [消息](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/demo.cpp#L345) 回看比赛过程 | 所有私有运行状态和完整数据库提交历史 |
| [Ghost](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/ghost.cpp#L294) | 对照另一段竞速轨迹和表现 | 两名玩家完整的可交互挑战状态 |
| [TeeHistorian](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teehistorian.cpp#L245) | 记录服务端运行过程中的玩家、[输入](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teehistorian.cpp#L443) 和相关事件 | 原进程可直接重新加载的完整内存镜像 |
| [队伍存档](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/save.cpp#L582) | 在允许的条件下恢复挑战 | 整场比赛过去每个时刻的画面 |
| [成绩记录](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L552) | 查询完赛时间、排行等长期结果 | 精确复原每个动作如何发生 |

如果问题是“乙在看到甲落地之前做了什么”，先看能获得的客户端回放和服务器时序记录。若问题是“重启后还能不能从这里继续”，应检查队伍存档和加载条件。若是“成绩为什么没有更新”，则要沿完赛资格、成绩任务与数据库记录逐段核对。

## 配置与版本兼容

### 哪些开关会改变实验结果

[专服启动入口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/main.cpp#L171) 注册命令并读取自动执行文件，随后处理命令行参数。游戏初始化阶段的 [LoadMapSettings](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L4644) 还会读取地图中的设置和对应 `maps/<地图名>.map.cfg`。比较两次运行时，保留最终生效参数比只保存一份启动命令更有用。

| 配置 | 主要影响 | 比较时要控制的变量 |
| --- | --- | --- |
| [sv_high_bandwidth](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L474) | 全局快照发送机会 | 实际快照间隔、带宽和服务端构建耗时，模拟步长保持不变 |
| [sv_preinput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L475) 与 [cl_antiping_preinput](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L26) | 是否提供和使用其他玩家提前输入 | 双方是否同队、符合版本和可见条件，以及是否真的收到相关消息 |
| [cl_predict](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L15) 与 [cl_antiping_players](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L21) | 本地和其他角色的预测选择 | 区分自己操作的响应、观察他人的延迟与校正幅度 |
| [sv_team 和队伍人数设置](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L615) | 是否允许单人、起点限制和团队成绩条件 | 分别测试普通合作队、公共队、练习和人数不足 |
| [sv_no_weak_hook](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L627) | 角色交互计算顺序相关行为 | 记录双端模拟阶段、角色遍历顺序及地图目标行为 |
| [sv_save_worse_scores](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h#L552) | 是否考虑保存较差成绩 | 先核对个人最佳、资格和本次用时 |

### 协议定义和旧客户端如何共存

[版本头文件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/version.h) 同时包含 DDNet 与不同 Teeworlds 协议版本信息。[协议定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py) 和 [另一套协议定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/seven/network.py) 由构建期工具加工。运行时也有针对协议的 [快照转换](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/sixup_translate_snapshot.cpp) 和 [差量编码器选择](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1123)。因此新增一个影响预测的字段，至少要检查五个位置。

1. 服务器在哪一步产生它，哪类接收者能得到它。
2. 网络对象怎样表达它的范围、精度和默认值。
3. 客户端收到后能否正确恢复并传入预测世界。
4. 旧版本缺失字段时，有没有明确的降级方式。
5. 若它影响中途读档或回放，是否要更新那些独立的数据格式。

例如新增一个限时改变跳跃能力的区域，单改角色显示颜色就无法驱动预测。应沿输入、角色核心、区域规则、网络表示、预测恢复和存档逐段核对，尤其检查到期时间用的是哪个时钟。

## 线程与故障边界

### 什么工作必须按步有序执行

世界中的移动、碰撞、队伍成员变更和终点判定彼此依赖。正常路径由服务端循环 [调用游戏更新](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3622) 组织顺序。数据库请求具有不可预测的延迟，适合交付后台执行。这两种工作的协调点是已提取的请求数据和完成结果。

```mermaid
flowchart TD
    Tick["游戏 Tick"] --> Make["提取请求与结果对象"]
    Make --> Queue["数据库请求队列"]
    Make --> Next["继续推进后续 Tick"]
    Queue --> Backup{"写请求且配置了备用写入？"}
    Backup -->|是| Local["处理备用写入"]
    Backup -->|否| Worker["数据库工作线程"]
    Local --> Worker
    Worker --> Flag["发布完成状态和具体结果"]
    Flag --> Read["游戏线程检查结果"]
    Next --> Read
    Read --> Apply["按任务状态更新玩家或队伍"]
```

[备用处理线程](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L215) 对配置了备用写入的相应请求做前置处理。[工作线程](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L338) 处理主写入及后续状态。具体业务函数还会依据写入阶段选择行为。例如 [读档处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/scoreworker.cpp#L1842) 对某些备用阶段直接返回。这意味着不同操作的备用语义必须逐项确认。

### 失败时优先保护什么

| 边界 | 可能失败的场景 | 应观察的实际动作 |
| --- | --- | --- |
| 客户端到服务端 | 输入迟到、角色不存在、尚未入场 | 连接状态检查、目标 Tick 调整与角色有效性 |
| 快照提取到网络 | 某位接收者的差量压缩后过大 | [超过允许片数时记录错误并跳过](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1134)，检查对象数量与基准状态 |
| 快照接收到游戏 | 丢片、找不到基准、重建校验不符 | 完整性检查、放弃异常状态和请求重新同步 |
| 成绩任务到数据库 | 主连接暂时失败、备用写入未配置 | 区分任务完成、任务成功及业务具体状态 |
| 队伍读档到当前世界 | 取得记录后成员不再满足恢复条件 | [检查恢复有效性并处理无效队伍](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/teams.cpp#L1249) |
| 记录文件到运行循环 | 启用 TeeHistorian 后出现写入错误 | [游戏更新中的错误处理](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/server/gamecontext.cpp#L1217) 可请求错误关闭，应监控磁盘和日志 |

作为扩展设计原则，客户端的预测值可以用于表现，最终完成时间应以服务端规则为依据。存档任务不能长期依赖可能被释放的旧角色指针。数据库任务回调需要能区分执行完成、业务拒绝和真实写入失败。

## 部署与扩容

### 如何组织多张地图

下面给出适合学习和小规模部署的参考拓扑。进程数量、集中监控和数据库布局由部署者决定。

```mermaid
flowchart TD
    Users["玩家选择服务器"] --> A["专服进程甲与地图甲"]
    Users --> B["专服进程乙与地图乙"]
    A --> LocalA["本地运行记录与可选备用写入"]
    B --> LocalB["本地运行记录与可选备用写入"]
    A --> SQL[("按部署配置的成绩与存档库")]
    B --> SQL
    A -.-> Metrics["集中观察更新、快照和任务耗时"]
    B -.-> Metrics
```

独立进程适合增加不同地图的总承载能力，同时形成故障隔离边界。多进程能否共享成绩和存档，还取决于数据库、表、地图身份和版本配置。增加第二个进程不会自动分担第一张地图同一批角色之间的实时物理计算。

### 怎样估算带宽和单图压力

假设一张图有 32 个正常接收快照的客户端，普通模式平均每秒 25 次，每位接收者每份压缩差量平均 600 字节。仅这部分有效载荷约为 `32 × 25 × 600 = 480,000 字节/秒`，即 3.84 Mbit/s。若发送机会变为 50 次且每份大小不变，算例变为 7.68 Mbit/s。

实际差量大小会随发送间隔、可见对象、基准年龄和事件数量变化，因此不能直接断言带宽必然翻倍。真实链路还包含包头、其他消息、地图下载与协议开销。CPU 则要同时测量世界更新和按接收者构建快照的成本。

[协议上限](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/protocol.h#L88) 中的 128 个客户端槽位描述这个版本的容量边界之一。实际承载能力还要结合硬件和地图测试。32 人分散在不同区域，与 32 人聚在同一平台上相互作用，对实体查询、可见性和发送量的影响会不同。

### 切图与停服的顺序

[切图路径](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3512) 会处理需保留的客户端数据、关闭原游戏上下文、发送地图信息、重置相应连接状态和时间轴，再初始化新地图。这意味着 Tick 100 在旧关卡和新关卡里可以分别出现。跨地图诊断时，日志应同时携带服务器实例和地图加载批次。

[正常停机](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3776) 包含断开连接、停止有关服务、关闭游戏、卸载地图和关闭数据库池。[连接池关闭](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/databases/connection_pool.cpp#L165) 会等待后台退出。发布时建议先通知玩家并给需要续玩的队伍留出保存时间，再核对任务结果和备份记录。进程被强制终止时，无法假设这一整套流程均已执行。

## 诊断与验证

### 从症状反推第一处差异

| 玩家看到的现象 | 先收集什么 | 下一步如何判断 |
| --- | --- | --- |
| 自己起跳有明显延迟 | 输入变化时刻、目标 Tick、预测开关、客户端帧时间 | 判断本地预测是否运行，还是画面本身停顿 |
| 同一个平台偶尔被拉回 | 双端相同 Tick 的位置、速度、跳跃标志、调参区和碰撞结果 | 定位第一处不同字段，随后再看表现平滑 |
| 单人顺畅，双人配合时校正剧烈 | 队伍交互条件、乙的输入到达时刻、双方更新次序 | 比较提前输入开启和关闭，确认预测世界是否包含乙 |
| 画面有时突然跳过一段 | 服务端补算次数、实际快照间隔、分片完成率和确认基准 | 区分服务端超时、丢片和客户端帧耗时 |
| 已过终点却没有团队记录 | 成员起终点标志、队伍状态、练习设置、人数及保存资格 | 先确认是否允许结算，再看数据库任务 |
| 存档能找到却不能恢复 | 地图、申请人、当前成员、等待条件、保存标识和删除结果 | 分清查询到记录、取得使用权、成功应用三个阶段 |
| 只有切图后出现异常 | 地图加载批次、当前 Tick、实体引用与快照基准 | 检查是否沿用了上一张图的时间或对象 |

### 可重复的隔离实验

下表是一套验证方案。网络延迟和丢包取值仅作实验输入，需在自有测试环境中按相同路线、相同地图和固定操作序列对照。这里没有提供未经实测的通过率。

| 实验 | 只改变什么 | 需要验证的结果 |
| --- | --- | --- |
| 1. 帧率与计时 | 分别限制为 30、60、144 FPS，使用同一份按 Tick 记录的输入 | 固定规则下服务端运动和完成 Tick 不受渲染帧数直接决定 |
| 2. 本地预测 | 在往返延迟 20、80、150 毫秒下分别开关预测 | 记录输入到首次显示的延迟，以及相同 Tick 的预测误差 |
| 3. 双人配合 | 同一段协作动作，开关提前输入并确认实际转发 | 比较校正距离、落点差异和新增发送字节 |
| 4. 快照丢失 | 隔离环境中分别丢弃完整快照和其中一片 | 确认不完整数据不会进入当前游戏状态，后续可用基准能恢复 |
| 5. 基准丢失 | 在测试夹具中移除明确需要的历史基准 | 观察确认置为 -1 以及重新建立可用快照的过程 |
| 6. 高负载补算 | 以可控工作量让部分循环超过 20 毫秒 | 记录每轮推进步数、实际快照间隔以及恢复到常态所需时间 |
| 7. 双人完赛 | 正常双人、未触发起点的成员离队、练习模式 | 分别核对队伍阶段、计时结果和是否创建保存任务 |
| 8. 读档竞争 | 两个测试请求指向同一份可消费的存档 | 核对删除行数、加载结果及最终有效队伍数量，检查后续应用失败的处理 |
| 9. 存档恢复 | 记录空中角色、队伍开关剩余时间和计时惩罚配置 | 恢复后核对速度、跳跃机会、角色关系、机关时长和总时间 |

建议记录世界步耗时的中位数、第 95 与第 99 百分位，以及一段时间内最长的连续超时。预测误差应比较**同一角色、同一地图批次、同一 Tick**。以当前画面坐标减去刚收到的历史坐标，会把正常的时间差也算作错误。

### 已有测试能帮助确认什么

| 上游测试 | 可以直接学习的内容 | 仍需补充验证 |
| --- | --- | --- |
| [gameworld_test.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/gameworld_test.cpp#L330) | 基础 Tick 与世界测试夹具 | 客户端与服务器对同一输入的长时对照 |
| [snapshot_test.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/snapshot_test.cpp#L9) | 快照校验与 [存储查找](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/snapshot_test.cpp#L73) | 真实分片乱序、丢失和恢复时序 |
| [network_test.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/network_test.cpp) | 网络层现有测试用例 | 有延迟条件下的双人操作体验 |
| [score_test.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/score_test.cpp#L317) | 团队排名与 [更新结果](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/score_test.cpp#L356) | 玩家离开、异步写入失败和读档竞争 |
| [teehistorian_test.cpp](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/test/teehistorian_test.cpp#L252) | 运行记录格式和行为 | 能否从同一场测试关联输入、权威状态和客户端显示 |

## 架构取舍与对照

| 问题 | 其他文档 | DDNet 最值得单独学习的部分 |
| --- | --- | --- |
| 服务器怎样拥有最终裁决权 | [Dedicated Server 的状态归属](Dedicated-Server.md#状态归属) | 共享角色算法的同时，将竞速资格、队伍状态和成绩提交保留在服务端 |
| 更新间隔如何处理 | [TrinityCore 的世界循环](TrinityCore.md#世界循环与线程模型) | 固定 50 Tick 与补算，快照构造另有自己的调度机会 |
| 如何让多人共享内容 | [AzerothCore 的地图调度](AzerothCore.md#世界与地图调度) | 同一关卡中的队伍规则、角色相互作用和按队伍区分的机关 |
| 怎样在预测后纠正 | [Luanti 的客户端预测](Luanti.md#客户端预测与校正) | 基准世界复制、按 Tick 重演历史输入，并按条件加入远端提前输入 |
| 持久化要保留哪些事实 | [通用服务器的持久化与结算](Dedicated-Server.md#持久化与结算) | 网络快照、队伍存档、成绩、回放和运行记录分别维护 |

这套架构最值得复用的是一组有明确边界的选择。角色核心对双端可用，输入有时间归属，快照有明确接收者与基准，预测有可重建的世界上下文，比赛有独立的成员状态机。相应代价也很具体。双端外围逻辑需要同步维护，调参或顺序的微小差异会放大成落点不同，跨版本字段和存档兼容还会增加测试组合。

若只需要简单合作场景，可以先做本地角色预测和远端快照插值。只有实测表明队友相互作用造成的误差显著时，再加入远端角色预测和提前输入。这样可以单独衡量每一项复杂度换来的体验改善。

## 学习与实现顺序

下面是一条独立实现类似架构的学习路线。每一步都能单独验证前一层是否可靠。

| 阶段 | 先实现什么 | 验证目标 |
| --- | --- | --- |
| 1. 单角色模拟 | 地面、方向、跳跃、固定步、移动与量化 | 同一初始状态与输入可以逐 Tick 输出一致字段 |
| 2. 权威世界 | 两名角色、明确的更新阶段和队伍交互条件 | 双人动作的先后顺序可解释、可重复 |
| 3. 联机输入 | 目标 Tick、输入历史、迟到和缺失策略 | 一位玩家短暂断流时其他玩家仍能继续 |
| 4. 状态同步 | 先发送可独立恢复的完整视图，再加入差量、分片和确认 | 丢包时能说明下一份状态从哪个基准恢复 |
| 5. 预测与表现 | 基准世界、预测副本、重演、插值和临时事件去重 | 本地响应及时，纠正前后都能按同 Tick 对照 |
| 6. 协作关卡 | 机关、团队计时、成员变化与练习路径 | 两人分开过线时只在条件满足后结算 |
| 7. 续玩与成绩 | 异步任务、队伍存档、相对时间、成员映射和结果核对 | 换时段继续时玩法状态一致，重复请求有可验证的处理结果 |

如果只沿一条源码路径精读，建议从 [控制采集](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/components/controls.cpp#L241) 开始，跟到 [输入接收](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1897)、[固定步调度](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3590)、[角色核心](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/gamecore.cpp#L195)、[快照构造](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L1027) 和 [客户端重演](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L2644)。最后回到 [角色显示位置](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp#L3764)，就可以回答最初的问题。甲按下跳跃后看到的位置是谁算出的，乙的动作何时参与，服务器又怎样让两个人回到可解释的共同结果。

## 参考与版本

- [DDNet 官方仓库](https://github.com/ddnet/ddnet) 与 [本文固定提交](https://github.com/ddnet/ddnet/commit/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4)。[版本文件](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/version.h) 中的发布版本宏默认值为 20.3。本文以提交内容为准。
- [项目说明与构建入口](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/README.md) · [CMake 目标](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/CMakeLists.txt) · [服务端配置示例](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/data/autoexec_server.cfg) · [配置定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/config_variables.h)。
- [官方服务器功能说明](https://ddnet.org/server/) 可用于对照团队、记录、超时保护和存档在玩家侧的表现。
- [网络对象定义](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/datasrc/network.py) · [协议常量](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/shared/protocol.h) · [服务端运行循环](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/engine/server/server.cpp#L3366) · [游戏客户端](https://github.com/ddnet/ddnet/blob/ff1e4dbd35ded1d229c69e3f50c1ce04517349f4/src/game/client/gameclient.cpp)。

本文根据固定版本源码做静态分析。流程图为相关路径的简化，架构动机与独立实现建议属于工程解读。延迟、位置、带宽和容量的算例用于说明计算方法。本文未进行编译开服、弱网实测、数据库故障注入或压力测试。

[返回学习目录](README.md) · [Dedicated Server](Dedicated-Server.md) · [TrinityCore](TrinityCore.md) · [AzerothCore](AzerothCore.md) · [Luanti](Luanti.md)
