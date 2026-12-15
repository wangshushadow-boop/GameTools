# Luanti 体素游戏引擎详细设计

**设计目标是让一片由玩家持续改造的世界，在有限的计算、网络和存储预算下长期运行。** 服务器需要在多人同时操作时给出统一结果，游戏作者需要能改变玩法，客户端还要及时显示身边的变化。

两位玩家同时来到一片从未探索过的山谷。甲放下箱子，往里面存了一组物品。乙看见箱子，打开后拿走一部分。两人离开，服务器卸载了这片区域。第二天再回来，山谷、箱子朝向、剩余物品都应该还在。

这段经历串起了 Luanti 的核心设计。**用地图块管理长期存在的空间，用活动区域控制模拟成本，用 Lua 定义交互规则，再为每个客户端分别维护它需要知道的内容。** 箱子是一个很好的例子。它有朝向、界面和库存，却无需像一只正在行走的动物那样持续执行更新函数。

本文以 [luanti-org/luanti 的固定提交 b9f2853b39](https://github.com/luanti-org/luanti/tree/b9f2853b39cef24b8c10b419a831c2819728486d) 为准。[构建文件](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/CMakeLists.txt#L16) 标注为 5.19.0 开发版本。案例来自仓库自带的 [Development Test](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/game.conf) 和引擎内置 Lua。文中的设计动机是根据源码分工做的解读，参数算例和调试练习用于学习。

## 阅读路线

| 想弄清楚的问题 | 建议顺序 |
| --- | --- |
| 引擎、游戏和世界为什么要分开 | [设计初衷](#设计初衷) · [从问题推导架构](#从问题推导架构) · [整体架构](#整体架构) |
| 哪些模块直接修改数据，哪些只负责展示 | [状态归属](#状态归属) · [目录结构](#目录结构) · [模块协作](#模块协作) |
| 单机与联机怎样共用一套世界规则 | [三种运行方式](#三种运行方式) · [启动和内容装配](#启动和内容装配) · [世界循环与线程模型](#世界循环与线程模型) |
| 世界很大时怎样控制计算成本 | [体素世界的数据模型](#体素世界的数据模型) · [地图加载与生成](#地图加载与生成) · [活动区域和时间](#活动区域和时间) |
| 如何让每位玩家看到身边的地形 | [连接和内容同步](#连接和内容同步) · [地图块流送](#地图块流送) · [客户端网格与渲染](#客户端网格与渲染) |
| 一次交互怎样从输入变成结果 | [Lua 扩展机制](#lua-扩展机制) · [放置和挖掘](#放置和挖掘) · [客户端预测与校正](#客户端预测与校正) · [多人箱子案例](#多人箱子案例) |
| 一块静止的方块如何变成移动对象 | [实体与观察者](#实体与观察者) · [从方块到掉落实体](#从方块到掉落实体) |
| 玩家离开或服务器重启后怎样继续 | [断线与恢复](#断线与恢复) · [持久化与恢复](#持久化与恢复) · [配置与版本升级](#配置与版本升级) |
| 上线后如何扩容和定位故障 | [部署与扩容](#部署与扩容) · [信任边界与故障隔离](#信任边界与故障隔离) · [性能与故障定位](#性能与故障定位) |
| 如何学习和实现这套设计 | [与前三篇对照](#与前三篇对照) · [学习与实现顺序](#学习与实现顺序) · [参考与版本](#参考与版本) |

第一次可以从多人箱子案例开始。每遇到一个陌生对象，问三个问题。它由谁创建？它只在玩家附近工作，还是始终存在？断线或重启后，谁负责把它恢复出来？

## 设计初衷

[Luanti](https://github.com/luanti-org/luanti) 是开源体素游戏引擎，原名 Minetest。理解它要先区分四种交付物。运行同一套引擎，可以加载不同游戏。选择同一游戏，又可以建立多个彼此独立的世界。

| 概念 | 负责什么 | 箱子例子 |
| --- | --- | --- |
| Engine 引擎 | C++ 运行时、网络、体素地图、物理、脚本接口、渲染和数据库 | 提供节点、库存列表、交互消息和存储能力 |
| Game 游戏 | 通过 `game.conf` 和一组模组组织可运行的游戏内容 | DevTest 选择提供哪些测试方块和实体 |
| Mod 模组 | 用 Lua 和资源定义一组具体规则，通过注册和回调进入引擎 | `chest` 模组声明箱子外观、容量、交互限制和回调 |
| World 世界 | 某次长期运行所使用的设置和可恢复数据 | 某坐标的箱子朝向、库存和同一片已生成地形 |

### 设计目标与取舍

| 设计约束 | Luanti 的做法 | 随之而来的成本 |
| --- | --- | --- |
| 世界可以不断探索，地形会被永久修改 | 将空间切为可独立加载、同步、保存的地图块 | 跨块光照、边界网格、相邻修改都需要协调 |
| 每个坐标都可能有内容 | 普通节点用紧凑数据，按类型共享定义，按需附加元数据 | 类型定义、位置数据和附加状态必须保持一致 |
| 玩家能看见远山，但远山上的所有物件无需每步都运行 | 加载、激活、发送和绘制分别作决定 | 看得见的区域可能没有持续模拟，重激活时需要时间策略 |
| 不同游戏需要不同规则 | 引擎提供机制，内置 Lua 给出默认行为，游戏模组组合和覆盖 | 排查一次交互可能要跨 C++、Lua 和网络协议 |
| 交互要迅速，多人又要看到一致结果 | 客户端可做局部预测，世界修改由服务器按规则处理并回传 | 预测失败后可能发生纠正，多个客户端不会在同一帧看到变化 |

一个经常被忽略的取舍是，普通石块不需要一个长期存活的脚本对象。给每一块石头增加独立更新函数，会让计算成本随节点数量增长。把大部分交互收敛到事件发生时，才能将计算预算留给真正发生变化的区域。

## 从问题推导架构

### 先确定哪些内容值得独立存在

试着从空白工程推导这套系统。最朴素的做法是把山谷里的每件东西都建成带位置、更新函数和网络编号的对象。它能表达箱子和动物，却也给每块岩石附加了大量相同开销。反过来，如果把一切都压进格子，连续运动、观察者和独立行为又会很难表达。

Luanti 采用两种主要表示，并允许按需附加状态。决定用哪一种的依据是**内容需要怎样变化**。

```mermaid
flowchart TD
    Idea["要表示一项世界内容"] --> Spatial{"固定占据一个网格位置？"}
    Spatial -->|是| Base["节点与共享定义"]
    Base --> Extra{"需要每个位置独有的数据？"}
    Extra -->|否| Simple["使用节点参数"]
    Extra -->|是| Meta["增加元数据或库存"]
    Meta --> Time{"需要定时处理？"}
    Time -->|是| Timer["增加节点计时器"]
    Time -->|否| Event["交互时触发回调"]
    Spatial -->|否| Motion{"有独立运动或可见性？"}
    Motion -->|是| Entity["活动对象"]
    Motion -->|否| General["玩家状态或模组级数据"]
```

一块石头只需节点定义，带方向的台阶需要位置参数，箱子需要独立库存，加工中的机器还需要定时处理。沙子静止时可用节点表示，失去支撑后临时切换为实体。这个选择比先划分仓库目录更重要，它决定后面谁更新、谁同步、谁保存。

### 再决定哪些成本可以共用

两名玩家站在一起时，生成同一座山的工作可以合并。两人背包的状态、已经收到的地形和面向各自的界面仍然要分开。两人向不同方向探索时，世界空间上的重叠减少，读盘、生成和缓存需求会随之上升。

| 设计问题 | 选择的边界 | 由此形成的子系统 |
| --- | --- | --- |
| 哪些数据可以共用一次计算 | 同一世界和空间坐标 | 地图缓存、Emerge 队列、生成器 |
| 哪些结果必须因人而异 | 每个连接已知的内容和观察权限 | RemoteClient、对象观察者、块确认 |
| 哪些规则可按游戏替换 | 内容定义和行为回调 | Lua 注册表、内置默认行为、游戏模组 |
| 哪些计算只影响画面 | 每个客户端的本地视角 | 客户端地图、网格生成、渲染 |
| 哪些事实必须跨进程存在 | 世界、玩家、认证和模组各自的数据 | 存储接口、序列化、版本兼容 |

### 适用范围和代价

这套架构适合可修改地形、长期建造、资源采集和大量用户自定义内容。若地图主要由不可修改的三角网格组成，节点参数、块级持久化和体素网格重建带来的成本可能不值得。若游戏强调高频对抗，需要另外验证运动裁决、时间精度和延迟补偿。可独立借鉴的部分包括单机与联机共用世界规则、按需激活内容、按观察者分发变化。

## 整体架构

### 进程与数据边界

```mermaid
flowchart TD
    A["客户端甲"] <-->|游戏协议| S["Server 与每个连接的状态"]
    B["客户端乙"] <-->|游戏协议| S
    S --> E["ServerEnvironment"]
    S --> Q["EmergeManager 加载与生成队列"]
    E --> M["ServerMap"]
    E --> O["玩家与活动对象"]
    Q --> M
    E <-->|事件与 API| L["服务端 Lua 环境"]
    G["内置脚本、游戏与模组"] --> L
    M --> D[("地图数据库")]
    O --> P[("玩家数据")]
    L --> K[("模组存储")]
```

这张图只画运行时的主要关系，认证与环境元数据的保存路径见后文。地图是多个系统汇合的地方。服务器环境决定哪些区域参与模拟，地图负责保存当前节点和块，生成线程补充尚不可用的区域，客户端连接各自记录已经收到的块。**同一块地形在服务器上可以只有一份当前数据，同时具有多份不同的发送进度。**

### 一项操作跨越哪些模块

| 发起方 | 接收方 | 传递什么 | 决定权 |
| --- | --- | --- | --- |
| 客户端输入与选取 | `Client` | 动作、目标、当前物品槽等 | 客户端决定提出什么请求、是否先给出局部反馈 |
| 网络分派 | `Server` | 操作码、包内容、连接身份 | 依据当前连接和玩家状态分派请求 |
| 交互处理器 | 脚本接口 | 玩家对象、物品栈和指向信息 | 调用相应物品或节点定义里的规则 |
| Lua 模组 | `ServerEnvironment` | 需要写入的位置、节点和元数据 | 运行节点生命周期，并通过地图接口修改世界 |
| `ServerMap` 与地图事件 | `Server` 和 `RemoteClient` | 节点变化、受影响块、元数据变化 | 决定发送局部更新还是让相关客户端重新取块 |
| `ClientMap` | 网格生成与渲染 | 本地节点、邻接数据、光照和材质 | 构造当前视角需要的画面 |
| 地图、玩家和模组存储 | 对应数据库接口 | 块数据、玩家记录、模组键值 | 按各自的持久化路径恢复数据 |

这里有两条独立的结果路径。客户端看到箱子说明显示路径有了结果。重新启动后箱子仍在，才验证了保存与恢复路径。调试时应分别留证。

## 状态归属

### 同一个箱子在各层分别是什么

| 状态 | 谁负责修改 | 何时创建或失效 | 恢复依据 |
| --- | --- | --- | --- |
| 箱子种类及其规则 | 游戏模组和引擎定义管理器 | 加载游戏内容时建立 | 当前世界选定的游戏、模组与版本 |
| 箱子位置、朝向和库存 | 服务端地图中的节点与元数据 | 放置、移动物品、移除或迁移时变化 | 已保存的地图块 |
| 玩家背包 | 服务端玩家库存 | 玩家加载后恢复，成功动作改变列表 | 玩家数据记录 |
| 哪位玩家收到箱子所在块 | 每个连接对应的 `RemoteClient` | 收到确认、缓存移除、块失效或断线时变化 | 重新接入并同步当前附近区域 |
| 已打开的界面和本地预测 | 当前客户端 | 打开、关闭、预测纠正和退出 | 根据最新可见状态重新建立 |
| 用于绘制箱子的几何体 | 客户端网格系统 | 网格任务完成、边界改变或缓存释放 | 由节点、邻居、定义和材质重新计算 |

同一个位置的库存只有一个服务器侧业务结果，两台客户端却可以处在不同显示阶段。仅改变界面不会写回世界，仅改变世界也不代表两位玩家的界面已经刷新。后续所有路径都围绕这个区别展开。

### 两个世界怎样隔离

世界甲和世界乙可以加载相同游戏和相同的 `chest:chest` 定义，在相同的 `(3, 5, 7)` 各放一个箱子。甲的箱子有十件物品，乙的箱子为空。这里发生活动的身份至少包含世界和位置。箱子类型名称只能回答它遵循哪套规则。

若把箱子清空后拆除，再在原地放一个新箱子，位置也相同。此时延迟操作还需确认操作针对的是否仍为原对象。对于需要跨时间追踪的自定义玩法，可以在元数据中增加实例标识或版本，执行前重新核对。这是给模组作者的建议，普通节点不会因此自动拥有永久实例编号。

### 把结果分成可重建与必须保存两类

玩家亲手修改过的山谷不能仅靠种子恢复。种子和生成参数描述最初如何生成，开采、建造和库存变化还需要已经写入的世界数据。反过来，网格、发送队列、当前可见对象列表通常可以重新计算。恢复系统的第一步是列出哪些变化一旦丢失就无法推导出来。

## 目录结构

按阅读任务整理主要目录。Luanti 有不少关键实现直接放在 `src/` 根部，只浏览 `src/server/` 会漏掉世界循环、服务端地图和环境的主体。

| 路径 | 主要职责 | 推荐入口 |
| --- | --- | --- |
| 仓库根目录 | 项目版本、构建选项、运行说明和示例配置 | [README](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/README.md) · [CMakeLists](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/CMakeLists.txt) · [配置说明](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/minetest.conf.example) |
| `src/` | 启动入口、核心数据结构、服务器协调、世界和地图 | [main.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/main.cpp) · [server.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp) · [serverenvironment.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp) |
| `src/server/` | 每个远端客户端的状态、服务端对象、玩家、库存和模组加载 | [构建清单](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/CMakeLists.txt) · [clientiface.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp) |
| `src/client/` | 游戏循环、输入、客户端地图、本地玩家、网格和渲染 | [game.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp) · [client.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp) |
| `src/network/` | 包格式、操作码、客户端与服务器处理器 | [协议](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/networkprotocol.h) · [服务端包处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp) |
| `src/network/mtp/` | 基于 UDP 的 MTP 连接及收发工作 | [连接实现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/mtp/impl.cpp) · [工作线程](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/mtp/threads.cpp) |
| `src/content/` | 游戏与模组内容发现、依赖关系、加载次序 | [mods.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/content/mods.cpp) |
| `src/mapgen/` | 地形生成器、群系、矿物、装饰物和预制结构 | [通用逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen.cpp) · [V7](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp) · [预制结构](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mg_schematic.cpp) |
| `src/script/` | 建立不同执行环境，按用途提供脚本能力 | [服务端脚本](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_server.cpp) · [地图生成脚本](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_emerge.cpp) |
| `src/script/cpp_api/` | C++ 调用 Lua，查找回调、传参、读取结果 | [物品](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/cpp_api/s_item.cpp) · [节点](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/cpp_api/s_node.cpp) · [实体](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/cpp_api/s_entity.cpp) |
| `src/script/lua_api/` | 将引擎能力暴露给 Lua | [地图读写](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_env.cpp) · [元数据](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_nodemeta.cpp) · [批量体素操作](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_vmanip.cpp) |
| `src/database/` | 定义数据库接口并实现不同后端 | [接口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database.h) · [SQLite](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp) · [PostgreSQL](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-postgresql.cpp) |
| `src/unittest/` | 以小范围测试说明底层数据行为 | [节点测试](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapnode.cpp) · [地图块测试](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapblock.cpp) |
| `builtin/` | 引擎随附的 Lua 入口，按运行环境加载基础功能 | [init.lua](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/init.lua) |
| `builtin/game/` | 注册机制、物品默认行为、掉落、认证等服务端基础规则 | [注册](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/register.lua) · [交互](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua) · [掉落](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua) |
| `builtin/emerge/` 与 `builtin/async/` | 地图生成与异步任务的 Lua 初始化 | [生成环境](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/emerge/init.lua) · [异步环境](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/async/game.lua) |
| `games/devtest/` | 用小型游戏展示和验证引擎特性 | [游戏描述](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/game.conf) · [箱子](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua) · [实体观察者](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/testentities/observers.lua) |
| `doc/` | Lua API、回调时机、类型定义与限制 | [同一提交的 Lua API](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md) |

### 容易混淆的几个文件

| 文件 | 它能回答的问题 |
| --- | --- |
| [server.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L668) | 网络发送、环境推进、地图事件和周期保存按什么顺序发生？ |
| [serverenvironment.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L853) | 哪些地图块被激活？节点计时器、脚本和活动对象何时更新？ |
| [map.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L162) | 修改一个节点时，元数据、光照和邻近块如何受到影响？ |
| [servermap.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L201) | 服务端如何准备生成区域、合并结果、读写地图数据库？ |
| [emerge.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L676) | 一个区域的请求如何在缓存、磁盘和生成器之间选择？ |
| [server/clientiface.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L83) | 服务器下一步给某位玩家发哪些块？ |
| [client/clientmap.cpp](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/clientmap.cpp#L399) | 客户端已有的地图块中，哪些进入绘制列表？ |

### 如果基于 Luanti 开发一款游戏，目录怎么规划

引擎目录说明机制放在哪里，游戏目录则要说明规则由谁维护。下面以独立的山谷建造游戏为例，展示一种可选的内容组织方案。`valley` 和下列业务模组名均为教学示例。模组入口、资源目录和依赖按 [Luanti 模组结构](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L283) 组织。

| 示例路径 | 职责 | 依赖原则 |
| --- | --- | --- |
| `games/valley/game.conf` | 描述游戏身份与相关选项 | 只承担游戏级配置，可参考 [DevTest](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/game.conf) |
| `games/valley/mods/terrain/` | 基础材料、矿物和地形生成 | 不依赖玩家是否在线，也不需要先加载箱子 |
| `games/valley/mods/containers/` | 容器节点、元数据、库存规则、界面和旧数据升级 | 对需要复用的操作公开明确的 Lua 函数 |
| `games/valley/mods/workshop/` | 加工配方、生产进度、定时器与产出 | 复用容器能力并声明依赖，集中维护消耗与产出规则 |
| `games/valley/mods/creatures/` | 生物行为、实体保存、激活和观察条件 | 用节点名称或分组查询环境，避免直接依赖其他模组的私有表 |
| `worlds/valley_01/` | 一份具体世界的设置、变化和玩家进度 | 与可重复部署的游戏代码分开管理，外部数据库需单独纳入备份 |

再打开其中一个模组。`mod.conf` 声明名称和依赖，`init.lua` 负责注册或按顺序加载具体文件。`nodes.lua`、`inventory.lua`、`migrations.lua` 可以分别放定义、交互规则与迁移，文件名由作者决定。`textures/`、`sounds/`、`models/` 则按所需媒体组织。实际入口可对照 [chest 的配置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/mod.conf) 与 [脚本拆分](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/init.lua)。

例如加工必须依赖容器，应在 [必需依赖](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/content/mods.cpp#L121) 中声明。如果箱子只是在安装某个统计模组后多显示一行信息，可以使用 [可选依赖](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/content/mods.cpp#L131)，并保留统计模组缺失时的正常行为。这样加载顺序、能力是否存在和功能降级就都有了明确依据。

## 模块协作

### 各模块对外承诺什么

下表将实际类和函数归纳为协作约定。每一行都给出输入、结果和非正常情况，便于从功能需求反推应该改哪个模块。

| 模块 | 接受什么 | 正常结果 | 无法完成时 |
| --- | --- | --- | --- |
| 游戏与模组装配 | 游戏路径、世界配置、依赖声明 | 可供运行期使用的定义与回调 | 冲突或必需依赖缺失需要在启动阶段处理 |
| 连接与消息处理 | 连接身份、协议状态和操作请求 | 找到对应处理器和当前玩家 | 未就绪或上下文不完整时不能按正常交互推进 |
| 世界环境 | 时间差、地图与活动对象 | 推进符合条件的规则，产生世界变化 | 目标区域不可用时，要区分延后和直接拒绝 |
| 地图与生成 | 块坐标、是否准许生成、世界参数 | 返回可用数据或安排后台任务 | 入队受限、生成被禁止、超出范围的结果不同 |
| 节点与物品规则 | 当前定义、目标位置、持有物品和玩家 | 允许、拒绝、修改物品栈或写入地图 | 需要按调用点约定解释返回值 |
| 库存动作 | 源和目标位置、列表、槽与数量 | 依据实际容量和双方许可移动物品 | 可能部分完成、完全拒绝或需要纠正预测 |
| 同步 | 地图事件、当前对象和每位客户端的已知集合 | 选择节点消息、块数据或对象增删 | 已失效的块需重新进入选择流程 |
| 持久化 | 待保存的地图块、玩家或模组数据 | 对应后端完成写入 | 要按失败的存储边界定位，客户端表现不能代替写入结果 |

### 内部依赖方向

```mermaid
flowchart TD
    Content["游戏内容和模组"] -->|注册与调用| API["Lua API"]
    API --> Env["环境、地图和库存能力"]
    Network["协议处理器"] --> Env
    Network -->|调用行为| Callback["脚本回调适配器"]
    Callback --> Content
    Env --> Interfaces["存储接口"]
    Interfaces --> DB["具体数据库后端"]
    Env --> Changes["地图与对象变化"]
    Changes --> Sync["按连接生成消息"]
    Sync --> Network
```

图中存在回调形成的调用环。例如 Lua 写入新节点，C++ 会在写入路径上调用这个节点的 `on_construct`，后者可能继续写入元数据。分析时应先判断是同一调用栈上的回调，还是排队后才消费的事件。前者可能在函数返回之前改变状态，后者则要考虑消费时对象是否仍然存在。

### 把一次需求拆成最少的改动

假设要增加“只能存放矿石的箱子”。先复用库存列表、界面与持久化，给节点增加放入许可规则，并覆盖同箱移动、交换和自动转移等相关路径。若增加“十秒后加工成锭”，再引入计时器、输入输出列表和状态标记。若所有箱子都要共用一个跨世界账户，问题已经变成跨世界数据归属和结算设计，需要单独定义存储、冲突处理与失败恢复。需求边界每扩大一次，模块之间需要保证的结果也随之变化。

## 三种运行方式

```mermaid
flowchart TD
    Start["启动参数与世界选择"] --> D{"专用服务器模式？"}
    D -->|是| Main["独立进程创建 Server"]
    D -->|否| Game["客户端 Game 初始化"]
    Game --> Addr{"指定了远端地址？"}
    Addr -->|否| Local["本进程创建 Server"]
    Addr -->|是| Net["连接已有服务器"]
    Local --> LocalClient["本地 Client 接入"]
    Local --> Thread["ServerThread 推进世界"]
    Main --> Thread
    Net --> Client["客户端帧循环"]
    LocalClient --> Client
```

| 运行方式 | 核心代码 | 服务器由谁拥有 |
| --- | --- | --- |
| 独立专服 | [main.cpp 的分支](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/main.cpp#L289) → [创建并启动 Server](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/main.cpp#L1265) | 独立进程持有世界，外层循环监控关闭请求 |
| 本地游戏或本机开服 | [未指定远端地址](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L705) → [Game::createServer](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L739) | 客户端进程同时持有本地服务器和客户端 |
| 连接现有区服 | [Game::connectToServer](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L958) → [Client::connect](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L397) | 当前进程使用已有的远端世界 |

在本地路径，[创建 UDP 套接字与 Server](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L769) 后启动服务，再进入客户端连接过程。单机也可以走库存操作、地图发送、模组回调这些共同路径。服务器和客户端同在一个进程，还能做[本地资源缓存复用](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L814)。

但运行方式仍会影响节奏。[Game::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L2111) 为本地服务器设置目标间隔并传入暂停状态，独立专服使用自己的配置。验证某个规则在单机和联机表现一致时，应把规则执行、暂停行为、传输延迟分别观察。

## 启动和内容装配

世界启动时要解决一个先后关系。游戏里有哪些节点和物品，必须在地图和客户端按定义解释它们之前准备好。模组注册期间能使用的对象，与玩家进入世界后能使用的对象也不同。

| 阶段 | 关键调用 | 完成后的条件 |
| --- | --- | --- |
| 选定世界与游戏 | [专服入口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/main.cpp#L1161) 和 [GameParams](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/gameparams.h) | 知道要打开的世界路径与游戏描述 |
| 收集模组 | [ServerModManager](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/mods.cpp#L21) → [内容配置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/content/mods.cpp) | 汇合游戏模组、世界的 `worldmods`、由 `world.mt` 等配置选用的附加模组，检查依赖和冲突 |
| 连接存储 | [Server::init](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L473) 中 [创建 ServerMap](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L519) | 准备服务端地图和数据库访问 |
| 注册内容 | [建立 Lua 和库存管理器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L527) → [加载内置脚本与模组](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L535) | 每个模组的 `init.lua` 执行后，触发 [on_mods_loaded](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/mods.cpp#L42) |
| 整理定义 | [整理媒体、别名和定义](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L542) | 为后续地图解释、合成查找和客户端资源同步准备数据 |
| 构造模拟环境 | [创建 ServerEnvironment](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L568) → [初始化地图生成器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L576) | 库存管理器、客户端管理和地图生成都关联到相应环境 |
| 对接运行期 | [脚本环境、异步初始化和地图事件接收](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L587) | 接通地图变化通知并载入环境元数据 |

一个实用判断是，`register_on_mods_loaded` 能用来检查别的模组是否完成定义注册，但此时不能假设玩家已经存在。需要访问刚加入的玩家时，应使用玩家加入事件。需要为新放下的箱子创建库存时，应使用节点构造回调。选择回调之前先确认状态属于哪一层。

## 世界循环与线程模型

### 哪个循环真正推进世界

[dedicated_server_loop](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L4317) 中有固定的 50 毫秒等待。它主要负责让外层程序响应退出信号和检查服务端异常。[Server::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L654) 在这个版本主要检查异步错误。真正的世界推进发生在 [ServerThread::run](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L118)。

```mermaid
flowchart TD
    Main["专服外层循环"] --> Check["检查异步异常和关闭信号"]
    Main -.->|设置目标间隔| T["ServerThread 读取设置"]
    T --> Send["AsyncRunStep 先尝试发送地图块"]
    Send --> Pause{"非初始步且时间差为零？"}
    Pause -->|否| Env["环境更新、对象同步、地图事件与保存"]
    Pause -->|是| Recv["使用本轮剩余时间接收消息"]
    Env --> Recv
    Recv --> Clock["测量本轮实际经过时间"]
    Clock --> T
```

线程先执行一次初始化步，随后按 [实际循环代码](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L151) 调用 `AsyncRunStep`，计算剩余时间并进入 `Receive`，再测出本轮耗时供下一轮使用。[发送地图块](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L680) 位于非初始零时间步提前返回之前。暂停世界模拟与完全停止网络工作是两个不同动作。

以 [通用默认配置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L496) 的 `dedicated_server_step = 0.09` 为例，目标间隔为 90 毫秒，约每秒 11.1 次。假设一次更新花了 25 毫秒，剩余收包预算约为 65 毫秒。若更新本身用了 120 毫秒，本轮已经超出目标。这个循环按实测时间推进，不能把 11.1 次当成保证频率，也不能据此推断客户端画面帧率。

### 一轮工作里的先后关系

| 路径 | 本轮关注的状态 |
| --- | --- |
| [SendBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L680) | 利用目前可用的块和各客户端已有记录组织发送 |
| [ServerEnvironment::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L742) | 更新活动区域、计时器、脚本与对象 |
| [液体变换](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L789) | 到达相应间隔后处理液体影响的块并产生地图事件 |
| [对象增删](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L879) 与 [对象消息](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L907) | 先维护客户端认识哪些对象，再分发对象消息 |
| [地图事件队列](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1031) | 按事件类型选择节点、元数据或地图块更新 |
| [周期保存](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1133) | 达到保存条件后分别调用地图、玩家和环境保存 |

### 线程之间怎样合作

| 执行位置 | 主要工作 | 等待或协调边界 |
| --- | --- | --- |
| 服务端主工作线程 | 消息处理、世界推进、同步组织、游戏规则 | 长时间的同步 Lua 回调会直接占用本轮时间 |
| [MTP 工作线程](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/mtp/threads.cpp) | 连接的收发和传输处理 | 传输已到达与游戏处理器已执行是两个时点 |
| [Emerge 工作线程](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L676) | 从存储取块、生成新地形、处理生成环境脚本 | [数据库读取](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L719) 与 [合并回世界](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L593) 使用不同的同步边界 |
| [客户端帧循环](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L472) | 输入、客户端模拟、界面和画面 | 依赖收到的状态和已经准备好的网格 |
| [客户端网格更新](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/mesh_generator_thread.cpp) | 将变化区域的体素内容转换为网格工作结果 | 客户端收到块后仍有网格处理成本 |

服务器把一部分地形计算交给后台线程，最终仍要把结果合回共享世界。若卡顿发生在合并阶段，增加生成线程可能只会增加等待合并的任务。诊断时应把排队、生成和合并时间拆开。

### 世界主循环伪代码

以下伪代码概括调度关系，省略初始化首步、锁和异常处理。它说明为什么世界推进、网络收包和渲染三者可以有不同频率。

```text
记录上轮实际经过时间
循环直到请求停止
    读取本轮目标间隔和暂停状态
    开始计时
    尝试给每个客户端选择并发送地形块
    如果本轮需要推进世界
        更新环境、活动区域和游戏逻辑
        处理到期的液体变化、对象消息和地图事件
        按各自条件保存修改
    根据剩余时间预算接收和处理消息
    将本轮实际耗时作为下一轮的时间输入
```

### 队列满了怎么办

| 队列或等待点 | 源码中的约束 | 诊断时要分开的两个量 |
| --- | --- | --- |
| 地图加载与生成 | [总数、每个请求方以及仅加载和允许生成的限制](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L377) | 未能入队的请求数量与已经入队的等待时间 |
| 客户端块发送 | [在途集合和候选扫描](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L116) | 等待服务器准备好的块与已经发出但未确认的块 |
| 共享世界合并 | [生成结果回写持有环境锁](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L596) | 生成计算耗时与等待或占用共享世界的时间 |
| 网格任务 | [任务队列](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/mesh_generator_thread.cpp#L198) 与 [结果回传](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/mesh_generator_thread.cpp#L316) | 体素数据是否已到达和几何是否已完成 |

提高队列上限只能让系统接纳更多等待中的工作。若生成器每秒能稳定完成 20 份不同区域的任务，持续每秒新增 30 份，则在没有合并、丢弃或限流的简化模型下，十秒后会多出约 100 份积压任务。此时要判断可以减少哪些重复需求，或哪一个阶段能提高吞吐。

## 体素世界的数据模型

### Node、MapBlock 和 Chunk

| 单位 | 典型用途 | 示例 |
| --- | --- | --- |
| `MapNode` | 一个网格位置上的基础数据 | 一格石头、一格空气、一个有朝向的箱子 |
| `MapBlock` | 地图加载、序列化、发送、标记修改的基本单位 | [边长 16](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/constants.h#L64)，包含 16 × 16 × 16 = 4,096 个位置 |
| `MapSector` | 通过水平坐标组织垂直方向的块 | [客户端先取 X、Z 所在列，再用 Y 找块](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L311) |
| 地图生成 Chunk | 生成器一次处理的目标区域 | 若 [chunksize](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L536) 为 5，目标区域含 5³ 个块，即 80³ 个节点位置 |
| 网格生成区域 | 客户端构造可绘制几何体的工作范围 | 需要读取邻接信息来判断面的显隐，不能把生成区域和网格任务一一对应 |

地图生成算例中，目标区域共 512,000 个位置。生成器为了处理边缘还会准备额外区域。[ServerMap::initBlockMake](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L201) 明确区分请求区域和带邻域的实际工作区。因此这个数字既不能直接当成一次网络包大小，也不足以估算整个生成任务占用的内存。

### 一个节点到底保存什么

[MapNode](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapnode.h#L119) 的主要字段包括 16 位 `param0`、8 位 `param1`、8 位 `param2`。以这些基础字段计算，每个位置 4 字节，每块共 16 KiB。这是展开全部节点时的字段量。[内容完全相同的块可以只存一份节点](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.h#L500)。这个估算未计入容器、元数据、光照相关辅助数据、对象和网格，也没有反映磁盘压缩效果。

| 层 | 放什么 | 为什么分开 |
| --- | --- | --- |
| [NodeDefManager](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodedef.cpp) 管理的节点定义 | 节点名称、纹理、碰撞形状、参数含义等 | 同类节点共享解释规则 |
| `param0` | 内容 ID | 运行时快速查定义，存储时还要考虑名称与 ID 的映射 |
| `param1` | 依节点定义解释，可承载昼夜光照等信息 | 同一类型在不同位置可处于不同照明条件 |
| `param2` | 依节点定义解释，可代表朝向、颜色、液体状态等 | [DevTest 参数案例](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/testnodes/param2.lua) 展示同一个字节的多种用法 |
| [节点元数据](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodemetadata.cpp) | 特定位置的文字、键值和库存 | 两个同类型箱子的内容可以完全不同 |
| [节点计时器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.cpp) | 某位置下一次定时行为的超时值与已过时间 | 需要定时的节点才需要对应记录 |

在 [MapBlock 成员](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.h#L560) 中可以同时看到节点元数据、静态对象和节点计时器。地图块承担了比“压缩一组方块”更多的职责。它还是许多位置相关状态的保存单位。

### 负坐标为什么容易出错

把一个轴上的节点坐标 `x` 换成块坐标时，采用向下取整的 `floor(x / 16)`。块内偏移为 `x − 16 × 块坐标`。对照 [getContainerPos](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/util/numeric.h#L33) 阅读，负数直接使用向零截断的整数除法会得到错误结果。

| 节点坐标 | 所属块 | 块内偏移 |
| --- | --- | --- |
| -17 | -2 | 15 |
| -16 | -1 | 0 |
| -1 | -1 | 15 |
| 0 | 0 | 0 |
| 15 | 0 | 15 |
| 16 | 1 | 0 |

所以 `(-1, 20, 16)` 位于块 `(-1, 1, 1)`，块内位置为 `(15, 4, 0)`。在这个位置修改箱子，可能影响 X、Z 方向的邻块网格。只在正坐标地图中心做测试，很难发现这种边界问题。

再留意 [AIR 和 IGNORE](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapnode.h#L40)。空气代表已知为空间可用的节点，`ignore` 可以表示尚不可用的数据。[Lua 查询接口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L7273) 中，`get_node` 在未加载区返回 `ignore`，`get_node_or_nil` 可以返回 `nil`。已加载区域内也可能存在 `ignore`。遇到未知数据时直接当作空气，可能让生成或建筑逻辑误判空间。

## 地图加载与生成

当甲和乙来到新山谷，两人的客户端分别需要附近数据。服务端能共享的工作是取到同一份地图内容。至于谁已经收到、谁需要重发，则由各自的连接记录决定。

```mermaid
flowchart TD
    A["甲需要块 P"] --> Q["按坐标排队与合并请求"]
    B["乙需要块 P"] --> Q
    Q --> M{"内存中已有可用块？"}
    M -->|是| Ready["可供后续使用"]
    M -->|否| D["必要时读取地图数据库"]
    D --> R{"复查后有可用块？"}
    R -->|是| Ready
    R -->|否| G{"允许生成且区域有效？"}
    G -->|否| Stop["本次无法提供目标块"]
    G -->|是| Gen["生成地形并执行生成脚本"]
    Gen --> Merge["合并结果与后处理"]
    Merge --> Ready
```

### Emerge 怎样处理重复工作

1. [RemoteClient::GetNextBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L83) 为该连接选择候选块，目标尚不可用时会走到 [enqueueBlockEmerge](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L367)。请求可以只许加载已有数据，也可以允许生成。
2. [入队逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L377) 检查总量和请求方限额，再按块坐标查找已有任务。已经排队的相同坐标可以合并标志、附加完成回调。达到限额时，请求也可能无法进入队列。此外，[正在生成的块组](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L204) 还要按生成区域起点判重，因为不同块请求也可能落入同一生成区域。
3. [getBlockOrStartGen](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L547) 判断内存中的块是否已经生成。需要读库时，[工作线程](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L716) 获取数据后重新调用判断函数。
4. 为什么读库后还要再检查一次？读库期间，另一个任务可能已经准备好该块。此时继续用较早的数据库结果覆盖内存，可能抹掉新变化。[内存优先分支](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L561) 就在处理这种竞争。
5. 仍需生成时，线程准备区域、执行生成器、调用生成环境脚本，最后进入 [finishGen](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L593)。共享世界的合并阶段持有环境锁。

### 以 V7 为例看一块新地形如何产生

[MapgenV7::makeChunk](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L299) 给出一种具体顺序。下表摘取主步骤，实际是否启用依赖生成器设置。其他生成器可以采用不同策略。

| 步骤 | 处理内容 | 为什么会影响后续阶段 |
| --- | --- | --- |
| [准备工作区](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L227) | 把目标与附近块准备到 `VoxelManipulator` | 跨边界查询可以在一片连续工作区中进行 |
| [基础地形](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L321) | 建立地表与基础材料分布 | 后续算法需要知道哪里有地面、空气或水 |
| [群系](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L329) | 根据环境条件应用不同地表材料 | 可用材料影响矿物、装饰物的放置条件 |
| [洞穴](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L335) 与 [矿物](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L355) | 改变地下空间和材料 | 顺序影响哪些已有节点可以被替换 |
| [装饰](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L363) 和 [光照](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp#L378) | 放置装饰、计算相应区域照明 | 几何变化会改变遮挡和光照传播 |
| [合并结果](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L276) | 将工作区的变化写回实际地图块 | 使其他系统能够访问生成结果和相关修改 |

想看生成器如何复用相同能力，可以将 [V7](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_v7.cpp)、[Flat](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_flat.cpp) 与 [Single Node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mapgen_singlenode.cpp) 并排阅读，再追到 [群系](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mg_biome.cpp)、[矿物](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mg_ore.cpp) 和 [装饰物](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapgen/mg_decoration.cpp) 的通用实现。

### 两个同名的生成回调

| 对照项 | 地图生成 Lua 环境 | 服务端普通 Lua 环境 |
| --- | --- | --- |
| 注册位置 | 由 [register_mapgen_script](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L8123) 引入独立脚本 | 由游戏或模组的普通初始化脚本注册 |
| 关键调用 | [工作线程调用 on_generated](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L750) | [finishGen 内的 environment_OnGenerated](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L627) |
| 时机 | 引擎完成当前块组的生成，尚未合并回共享地图 | `finishBlockMake` 之后，仍处于环境锁覆盖的阶段 |
| 能访问什么 | [回调参数中的 VoxelManip、范围和块种子](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L8129) | [普通服务端回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L6924) 接收范围和块种子，可使用相应服务端接口 |
| 适合的工作 | 以目标区域和种子为输入的地形加工 | 确实需要访问服务端环境的后处理 |

这解释了一个常见性能问题。两个函数都叫 `on_generated`，执行环境和持锁条件却不同。把大量纯地形计算放在共享环境回调里，会延长其他工作等待环境的时间。反过来，把依赖在线玩家或其他区域的逻辑直接搬进生成环境，又会碰到 API 和数据范围限制。

## 活动区域和时间

### 一块地形可以处于哪些状态

以下维度彼此有关，但不能合并成一个 `loaded` 布尔值。

| 维度 | 谁在维护 | 为真能说明什么 |
| --- | --- | --- |
| 已保存 | 地图数据库 | 有可供恢复的历史数据 |
| 已加载 | 服务端地图缓存 | 内存里存在相应块，还要检查是否完成生成 |
| 已激活 | `ServerEnvironment` | 参与相应的区域模拟，例如节点计时器和活动对象处理 |
| 已发送或已确认 | 特定 `RemoteClient` | 该连接的地图传输有了进展 |
| 已构建网格 | 客户端网格系统 | 已有可以用于后续绘制的几何结果 |
| 当前绘制 | 客户端地图与视角 | 当前帧选择了这个区域参与绘制 |

在 [通用默认设置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L475) 中，`active_block_range` 为 4，`active_object_send_range_blocks` 为 8，`max_block_send_distance` 为 13。这三个数都是查看配置时的起点，各自还有筛选条件和可能的覆盖。不能把三个数字简单解释为三个必定填满的同心球。

### 什么时候执行哪种规则

| 机制 | 触发条件 | 适合的任务 | 主要成本与限制 |
| --- | --- | --- | --- |
| [Globalstep](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L6901) | 普通世界步中调用已注册函数 | 少量全局调度、按时间积累的周期任务 | 每步扫描全世界或所有节点会放大开销 |
| [节点计时器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L9268) | 指定位置的定时记录到期 | 某台机器完成一轮加工 | 离开活动区后的时间需要单独定义 |
| [ABM](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/blockmodifier.cpp#L133) | 在相应间隔，对活动区域的匹配节点按条件、概率处理 | 草地扩散等分布式环境变化 | 成本与扫描区域、匹配数量及每次回调有关 |
| [LBM](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L10768) | 地图块激活时，按节点条件和引入时间处理 | 为旧地图补字段、升级旧节点 | 要区分一次性迁移与每次激活执行 |
| [实体 on_step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/luaentity_sao.cpp#L144) | 相应活动对象被推进 | 有独立位置、速度和行为的对象 | 成本随同时活跃的对象数量和逻辑复杂度增长 |

[ServerEnvironment::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L853) 中可以依次找到 [活动区域管理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L881)、[节点计时器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L970)、[ABM](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L1004)、[全局脚本与异步结果](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L1062) 和 [活动对象更新](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L1088)。它们有各自的间隔或条件。观察到一次世界更新，并不意味着每种规则都运行了一遍。

### 离开山谷以后，机器还会继续生产吗

```mermaid
flowchart TD
    Active["区域活跃"] --> Leave["玩家离开且无其他激活条件"]
    Leave --> Stop["停止常规活跃更新"]
    Stop --> Keep["数据可能仍在缓存"]
    Keep --> Unload["满足卸载条件后释放"]
    Keep --> Back["再次激活"]
    Unload --> Load["重新加载已保存数据"]
    Load --> Back
    Back --> Time["计算游戏时间差"]
    Time --> Obj["恢复静态对象"]
    Obj --> LBM["应用符合条件的 LBM"]
    LBM --> Timers["推进已有节点计时器"]
    Timers --> Active
```

[activateBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L545) 使用世界游戏时间与块时间戳的差值，先激活存储的对象，再运行符合条件的 LBM，然后推进计时器。读库与激活发生在不同阶段。这里的游戏时间差也不能直接替换成服务器停机期间的现实时间。

假设一台机器每 30 秒加工一次，所在区域离开活动范围 300 秒。若规则要求补算十轮，就要明确输入是否足够、输出是否放得下、哪一轮应该停止。可以按经过时间估算候选次数，再用资源和容量限制实际次数。不能仅凭计时器再次触发，就认定引擎已经自动重放十次完整生产逻辑。

## 连接和内容同步

同一个 Luanti 客户端可以连接内容不同的游戏。连接过程中，客户端除了建立玩家身份，还要了解这次游戏的物品、节点定义以及需要的媒体资源，才能正确解释地图内容。

```mermaid
sequenceDiagram
    participant C as 客户端
    participant S as 世界服务器
    participant R as 定义与媒体
    participant E as 玩家环境
    C->>S: 发起连接与版本协商
    S-->>C: 协商结果与认证流程
    C->>S: 认证后继续初始化
    S->>R: 获取物品和节点定义及媒体清单
    S-->>C: 下发定义与资源信息
    opt 本地缺少资源
        C->>S: 请求所需媒体
        S-->>C: 返回资源数据
    end
    C->>S: 客户端准备就绪
    S->>E: 完成玩家进入流程
    E-->>S: 触发玩家加入相关回调
```

这是一条简化的常规接入路径。缓存、媒体获取方式、协议版本和失败分支会改变细节。

| 阅读位置 | 要确认的内容 |
| --- | --- |
| [Init](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L45) 与 [Init2](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L271) | 建立连接后何时可以发送本次游戏的定义 |
| [发送物品与节点定义](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L298) | 客户端如何获得解释内容 ID 所需的信息 |
| [媒体通告与请求](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L306) 和 [客户端媒体管理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/clientmedia.cpp) | 客户端缓存与缺少资源的处理 |
| [客户端发送 Ready](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L1942) 与 [服务器接收 Ready](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L346) | 资源准备和玩家进入分属不同阶段 |
| [加入玩家回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L397) | 模组何时可以响应玩家正式加入 |

### 同一条连接为什么需要多种消息语义

[连接工厂](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/connection.cpp) 使用 UDP 套接字创建 MTP 连接。在此协议上，操作码表还会选择通道和是否可靠传递，具体消息可以有各自策略。

| 消息 | 方向 | 本版本表中通道与可靠性 | 业务含义 |
| --- | --- | --- | --- |
| [PLAYERPOS](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientopcodes.cpp#L166) | 客户端到服务端 | 通道 0，不可靠 | 位置持续更新，后续样本能提供较新状态 |
| [INTERACT](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientopcodes.cpp#L188) | 客户端到服务端 | 通道 0，可靠 | 放置、挖掘等离散操作 |
| [BLOCKDATA](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serveropcodes.cpp#L146) | 服务端到客户端 | 通道 2，可靠 | 传送地图块内容 |
| [GOTBLOCKS 与 DELETEDBLOCKS](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientopcodes.cpp#L167) | 客户端到服务端 | 通道 2，可靠 | 报告收到或已从客户端缓存移除的块 |
| [ADDNODE 与 REMOVENODE](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serveropcodes.cpp#L147) | 服务端到客户端 | 通道 0，可靠 | 表达局部节点增删 |
| [活动对象消息](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serveropcodes.cpp#L164) | 服务端到客户端 | 表中默认通道 0，另有不可靠路径 | [实际发送点](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L995) 区分可靠与不可靠消息 |

可靠传递主要解决消息送达问题。它无法证明玩家的操作符合规则、地图已经画出，或数据库事务已经完成。地图块还要维护应用层确认，原因就在下一节。

## 地图块流送

### 服务器为每位玩家单独选块

[Server::SendBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L2615) 收集各客户端的候选项。[RemoteClient::GetNextBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L83) 结合玩家位置、发送限制、当前扫描进度以及正在发送和已发送集合筛选。候选块可用后，服务器按发送预算处理队列，再调用 [SentBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L2679)。

```mermaid
stateDiagram-v2
    state "可重新选择" as Eligible
    state "等待加载或生成" as Emerge
    state "已发出，等待确认" as Flying
    state "该客户端已确认" as Known
    [*] --> Eligible
    Eligible --> Emerge: 数据尚不可用
    Emerge --> Eligible: 后续扫描再次检查
    Eligible --> Flying: 选中并发送
    Flying --> Known: 对应记录仍在且收到确认
    Flying --> Eligible: 发送期间块已失效
    Known --> Eligible: 客户端卸载或需要重发
```

这是对连接状态的概括。等待生成由 Emerge 队列处理。`RemoteClient` 自己维护的关键集合是 `m_blocks_sending` 和 `m_blocks_sent`。

| 函数 | 记录变化 | 设计意图 |
| --- | --- | --- |
| [SentBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L424) | 加入正在发送集合 | 防止后续扫描反复选中同一份工作 |
| [GotBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L413) | 成功从在途集合移除后，才写入已确认集合 | 已经失效的发送记录不能仅靠一条迟到确认恢复 |
| [SetBlockNotSent](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L431) | 清除相应记录并调整扫描进度 | 允许后续重新选取该块 |
| [DeletedBlocks 处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L534) | 得知客户端已移除相应块 | 玩家返回时需要有机会再次收到数据 |

思考一个时序。服务器发出块 P，随后 P 的变化要求整块重发，服务器清除了在途记录。如果旧确认在下一次发送之前到达，`GotBlock` 找不到原记录，就不会把 P 直接设为已确认。这个例子说明了集合检查的意义。这里按位置维护记录，不能由此推导出每个块都具备任意版本之间的精确确认机制。

### 修改一格为什么有时需要重发一整块

[地图事件处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1040) 区分节点增删、节点交换、元数据变化和更广泛的区域修改。近处可以走精细消息，远端相关块可被标记为需要重新发送。大量事件或批量修改时，选择细粒度消息的条件也会变化。

对于箱子，放下时改变的是节点，存入物品时主要改变的是节点元数据，附近实体走动又走活动对象消息。只抓一种包，很难解释玩家眼中看起来连续发生的三件事。

## 客户端网格与渲染

[handleCommand_BlockData](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L291) 把收到的内容反序列化到本地地图。接着 [提交带边界的网格更新任务并登记确认](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L337)。这个顺序能解释为什么服务器看到块已确认，而客户端仍然暂时没有显示地形。

```mermaid
flowchart TD
    Receive["收到块数据"] --> Map["更新客户端地图"]
    Map --> Task["提交本块与相关边界的网格任务"]
    Task --> Ack["加入收到块的确认列表"]
    Ack --> Net["批量回报服务器"]
    Task --> Worker["网格工作线程取任务"]
    Worker --> Mesh["根据节点、邻居和材质生成几何"]
    Mesh --> Result["返回网格结果"]
    Result --> Draw["筛选可见区域并绘制"]
```

| 处理阶段 | 对照源码 | 要回答的问题 |
| --- | --- | --- |
| 邻接变化 | [addUpdateMeshTaskWithEdge](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L1804) 与 [按节点更新](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L1809) | 为什么方块变化有时影响相邻区域？ |
| 工作线程 | [MeshUpdateWorkerThread::doUpdate](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/mesh_generator_thread.cpp#L299) | 队列何时取出任务，生成结果中带回哪些信息？ |
| 几何构造 | [MapBlockMesh](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/mapblock_mesh.cpp#L455) 与 [内容网格](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/content_mapblock.cpp) | 哪些面需要生成，特殊形状如何处理？ |
| 观察范围 | [ClientMap::updateDrawList](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/clientmap.cpp#L399) 与 [renderMap](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/clientmap.cpp#L1025) | 已有网格中哪些进入当前画面？ |
| 确认路径 | [客户端发送 GOTBLOCKS](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L529) → [服务端接收](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L404) | 服务器何时更新连接的地图记录？ |

例如两个不透明方块分处块边界两侧。原来共享的面可以隐藏，挖掉其中一个后，另一个方块原本被遮住的面就可能需要生成。只重建发生写入的那一块，邻块可能仍保留旧几何。排查边界破面时，先检查客户端两个位置上的节点值，再检查两侧网格任务和结果。这样能把数据错误与几何更新错误区分开。

## Lua 扩展机制

### 一次调用如何跨越两种语言

```mermaid
flowchart TD
    Init["模组 init.lua"] --> Register["注册节点、物品和回调"]
    Register --> Lua["Lua 定义表与函数"]
    Register --> Def["C++ 内容定义管理器"]
    Msg["C++ 处理玩家交互"] --> Call["cpp_api 进入 Lua"]
    Call --> Lua
    Lua --> Rule["执行默认行为或模组规则"]
    Rule --> Api["lua_api 调用引擎能力"]
    Api --> World["修改地图、对象或库存"]
    Def --> World
    Rule --> Result["返回物品栈或规则结果"]
    Result --> Msg
```

读源码时先分清调用方向。以 `core.register_node` 为例，[内置包装函数](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/register.lua#L315) 将类型设为节点，随后进入 [通用物品注册](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/register.lua#L235) 和 [底层注册接口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_item.cpp#L572)。因此一个可放置节点可以同时有背包中的物品行为和世界中的节点行为。

交互发生时方向反过来。C++ 通过 [item_OnPlace](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/cpp_api/s_item.cpp#L55) 调用 Lua 定义的放置逻辑。Lua 又能通过 [l_set_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_env.cpp#L170) 请求引擎改地图。回调结束后，处理器还要检查返回的物品栈。只读一侧，常常会漏掉最后的库存变化。

### 先决定代码应在哪个环境执行

| 执行环境 | 适合做什么 | 边界 |
| --- | --- | --- |
| [服务端游戏脚本](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_server.cpp) | 游戏规则、玩家交互、节点和活动对象 | 普通世界回调需要控制同步耗时 |
| [地图生成环境](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_emerge.cpp) | 按区域和种子批量生成内容 | 通过专用脚本注册，遵守生成环境 API 与工作区范围 |
| [异步任务](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L8055) | 将可独立计算的工作交给后台，结果回到回调 | 不应假定异步环境可以直接操作原来的玩家或共享普通 Lua 全局表 |
| [客户端脚本环境](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_client.cpp) | 在客户端允许的能力范围内处理本地逻辑 | 受客户端设置与服务器限制影响。服务器下发定义和媒体不代表同步执行同一份服务端模组代码 |
| [主菜单环境](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/scripting_mainmenu.cpp) | 游戏外的菜单、内容和世界选择 | 此阶段可能没有运行中的游戏世界 |

[core.after](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L8025) 用于延后执行，[core.handle_async](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L8067) 用于异步处理。把一个耗时计算改成一秒后运行，只会改变它何时占用执行时间。需要后台执行时，先划清输入和输出，并考虑结果回来时玩家已离开、节点已被替换等情况。

### 同一功能放在哪一层

| 需求 | 优先选择 | 判断依据 |
| --- | --- | --- |
| 普通箱子允许放多少物品 | 节点定义的库存许可回调 | 规则只属于这种容器 |
| 所有符合条件的旧箱子补充版本标记 | LBM 与元数据 | 按块激活逐步完成升级 |
| 新增地形材料和自然分布 | 注册节点并使用生成器已有的矿物或装饰能力 | 可由现有数据定义表达 |
| 在大块区域里生成特殊结构 | 生成环境和 VoxelManip | 减少大量独立节点读写，明确边界处理 |
| 改变底层块传输和确认机制 | C++ 协议、双方处理器及连接状态 | 需要客户端和服务器同时理解新的消息语义 |

## 放置和挖掘

现在回到山谷。甲选中箱子，对着地面按下放置键。在一次成功交互中，客户端能先显示反馈，服务器再判断实际应该发生什么。

```mermaid
sequenceDiagram
    participant C as 客户端甲
    participant S as 服务端处理器
    participant L as Lua 物品与节点规则
    participant M as 地图与环境
    participant B as 客户端乙
    opt 可以进行放置预测
        C->>C: 临时更新本地节点与网格
    end
    C->>S: INTERACT_PLACE 与指向信息
    S->>L: 当前物品栈和玩家上下文
    alt 默认路径允许放置
        L->>M: add_node 写入目标
        M->>L: 新节点构造回调
        L-->>S: 返回更新后的物品栈
        S-->>C: 同步库存并处理节点预测
        S-->>B: 发送相应地图变化
    else 被已有节点交互接管或拒绝
        L-->>S: 返回该分支处理结果
        S-->>C: 按真实状态处理预测差异
    end
```

### 沿默认放置路径走一遍

1. [Game::nodePlacement](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L2978) 根据客户端已有定义和指向信息尝试预测。一条成功的预测路径会先 [写入本地节点，再发交互请求](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L3189)。其他分支也可以只发请求。
2. [Client::interact](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L1120) 将操作打包。服务端 [操作码表](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serveropcodes.cpp#L71) 把它分派给 [handleCommand_Interact](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L932)。
3. 面向节点的放置路径会走到 [item_OnPlace](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L1225)。[内置 item_place](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L337) 可能把请求交给目标节点的右键行为，也可能继续执行 [item_place_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L144)。这就是对着已有交互物使用物品时，打开界面和放置新节点可能分流的地方。
4. 默认放置逻辑选择实际位置、检查是否允许建造、处理朝向，再调用 [core.add_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L286)。这个接口 [转到 set_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/script/lua_api/l_env.cpp#L213)。模组若重写默认行为，需要自行考虑仍需保留哪些检查。
5. [ServerEnvironment::setNode](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L597) 按定义调用旧节点销毁相关回调，经 [addNodeWithEvent](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L233) 改地图，再调用新节点构造回调。随后 Lua 放置逻辑还可以触发 [after_place_node 和全局放置回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L299)。
6. C++ 处理器 [应用返回的物品栈并处理放置预测](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L1228)。地图事件另由服务器组织发送。这里同时有角色背包和世界节点两份状态。

### 连续切换外观时，为什么要分清 set 和 swap

| 操作 | 关键语义 | 使用场景 |
| --- | --- | --- |
| [set_node / add_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L597) | 进入替换流程，原有元数据可能被清除，按定义执行构造和销毁回调 | 创建一个全新的容器 |
| [swap_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L655) | [保留已有元数据并跳过构造和销毁回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L7266) | 已有机器在工作和闲置两种节点外观间切换 |
| [remove_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L630) | 移除节点，走相应地图修改路径 | 清理某位置上的节点 |
| [node_dig](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L490) | 按挖掘规则检查、处理掉落、移除并通知 | 玩家按游戏规则挖掘 |

例如将正在工作的机器替换为空闲外观时，若两个定义共用库存格式，`swap_node` 能避免重新构造和清空库存。但如果新节点使用不同的字段或列表，保留旧数据同样可能出错，这时需要显式迁移。

挖掘也有相同的分层。客户端有 [开始和完成挖掘](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/game.cpp#L3261) 的过程，服务器再调用 [node_on_dig](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L1183)。默认 Lua 逻辑会检查 [can_dig](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L496)、处理 [掉落](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L555) 并调用 [挖掘后回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/item.lua#L602)。直接改地图的工具若还要求完整的游戏行为，必须逐项确认哪些语义会被跳过。

## 客户端预测与校正

客户端应尽快响应玩家输入，但每种操作允许提前展示的结果不同。看到角色移动、预测某处将出现箱子、认定库存已经改变，这三个决定涉及不同风险。

| 场景 | 客户端可以先做什么 | 服务器如何影响后续结果 |
| --- | --- | --- |
| 本地玩家移动 | 先按输入推进本地角色 | [MovePlayer 消息](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L572) 可直接修正本地位置，并让主程序处理视角 |
| 放置与挖掘 | 根据当前定义、目标和本地地图临时改动节点 | [fixupNodePrediction](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L876) 检查是否需要把当前位置的真实节点发回 |
| 库存操作 | [客户端动作处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L618) 对支持的路径做本地反馈 | 服务端按真实库存和回调处理，必要时更新客户端列表 |
| 其他活动对象 | 根据前后收到的目标值平滑显示 | 服务器决定对象状态与接收者，客户端决定两次消息之间的表现 |

### 一次预测正确，为什么还可能需要纠正

设甲在本地预测箱子放置成功，服务器也允许了这次操作。但在操作前，服务器已经向甲发出包含旧地面的整块数据。若这份旧数据稍后覆盖本地地图，箱子仍可能短暂消失。[服务器的纠正逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L892) 因而也会检查相关地图块是否仍在传输。这里同时考虑了规则结果和另一条更新路径的时序。

### 远端对象怎样平滑显示

[通用客户端对象的 SmoothTranslator](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/content_cao.cpp#L66) 收到新目标时保存当前显示值和目标值，用提供的更新间隔或估算的间隔计算过渡。[translate](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/content_cao.cpp#L83) 再按帧时间推进比例。对于标记为终点的目标，比例上限为 1。允许继续运动的情况可到 1.5。

按这里的一维公式推演，旧显示值为 0、目标为 10、过渡时间为 100 毫秒，经过 50 毫秒时，比例为 0.5 × 0.8 = 0.4，显示值为 4。若一直没有新目标，经过 200 毫秒时，终点模式最多到 10，允许继续运动的模式最多到 15。这个算例描述单个平滑器的行为，具体对象还可能有物理、附着和局部状态分支。

选择这种策略的好处是能在更新之间继续运动，代价是突然停下时可能出现位置回拉。验证弱网时建议分别记录本地角色纠正距离、远端表现误差和节点预测被撤回次数。三个指标分别对应不同的用户体验。

## 多人箱子案例

这个案例可直接从 [DevTest 的 chest 模组](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/init.lua) 开始阅读。它故意让不同操作具有不同数量上限，便于观察引擎究竟调用了哪个回调。下面的数字属于这份测试内容。

### 箱子由哪些状态组成

| 事实 | 放在哪里 | 源码中的具体做法 |
| --- | --- | --- |
| 这是哪种节点 | 注册定义 | [注册 chest:chest](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L6)，提供纹理和 `4dir` 朝向解释 |
| 这个箱子面向哪里 | 当前位置节点的 `param2` | 由放置时的参数决定 |
| 打开时画什么界面 | 当前位置元数据中的 `formspec` | [on_construct](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L15) 描述箱子列表和当前玩家背包的布局 |
| 真实库存有多大 | 元数据关联的 `Inventory` | [设置 main 列表大小](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L23) 为 8 × 4，共 32 格 |
| 能否挖走 | 节点的 `can_dig` | [检查 main 是否为空](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L26) |

Formspec 描述界面应展示哪些列表。界面里有 32 个位置，并不会自动在服务器创建 32 格库存。真正创建容量的是 `inv:set_size`。如果界面大小与列表大小配置不一致，先检查真实列表，再检查显示范围。

### 把 24 个物品放进去，会发生什么

假设源格有 24 件同类物品，目标为空、物品可堆叠且容量足够，玩家没有其他额外限制，执行一次普通跨库存移动。

```mermaid
flowchart TD
    A["甲请求移动 24 件"] --> Resolve["解析来源和目标库存"]
    Resolve --> Same{"同一个库存？"}
    Same -->|是| Move["调用 allow_move"]
    Same -->|否| Pair["检查目标 allow_put 与来源 allow_take"]
    Move --> Count["综合允许量、持有量和槽限制"]
    Pair --> Count
    Count --> Valid{"实际可移动量大于零？"}
    Valid -->|否| Undo["结束并按需纠正客户端预测"]
    Valid -->|是| Apply["执行移动"]
    Apply --> Notify["调用结果回调并标记库存变化"]
    Notify --> Player["更新受影响的玩家库存"]
    Notify --> Meta["更新节点元数据与相关客户端"]
```

| 操作 | 测试模组给出的许可 | 单次普通移动示例 |
| --- | --- | --- |
| 从玩家背包放入箱子 | [allow_metadata_inventory_put](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L31) 返回 10 | 请求 24，最多放 10，源格剩 14 |
| 从箱子拿到玩家背包 | [allow_metadata_inventory_take](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L35) 返回 20 | 若箱子已有 24，最多取 20 |
| 在同一箱子中换格 | [allow_metadata_inventory_move](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua#L39) 返回 30 | 若箱中有 24，且无其他限制，可以移动 24 |

三行是独立场景。实际引擎会继续检查可用数量、目标容量和交换条件。带自动分配、交换或多个动作的操作需要分别跟踪，不能把一次许可值当成整个界面的总容量。

1. [handleCommand_InventoryAction](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L562) 解析请求，检查操作所涉及的库存，再 [调用动作实现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L751)。
2. [IMoveAction::apply](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L232) 分清同一库存与跨库存。[两种许可路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L383) 分别调用 `allowMove` 或 `allowPut`、`allowTake`，再 [限制实际数量](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L430)。
3. 数量为零时，[拒绝分支](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L440) 还考虑客户端已做过的预测。允许移动时，代码会走到 [实际物品移动](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L473)。
4. 之后才是 [结果通知与标记修改](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L595)。[ServerInventoryManager](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/serverinventorymgr.cpp#L56) 根据库存位置类型继续处理。玩家身上的物品和世界里的容器走向不同的持久化位置。

### 两个人同时取最后一件物品

假设两人都看到了最后一件物品，两个客户端先后发来请求。普通处理路径中，先执行的动作改变服务器库存。后执行的动作需要基于当时的源列表和槽位内容处理。两人屏幕上的旧状态不能用作第二次发放的依据。

这里可以学到三条具体原则。

- **许可阶段只判断。** 如果在 `allow_take` 中先给经验，后续又因目标限制取消或缩小本次移动，就会产生多发。需要按成功数量计分时，应关注结果回调。
- **数量变化和位置变化分开。** 在同一个箱子内移动只改变排列，从箱子取到玩家手里才改变持有关系。
- **另查持久化边界。** 内存里两个请求顺序正确，还需要确认跨玩家数据和地图块保存时遇到中断会怎样。后文专门说明。

## 实体与观察者

节点适合描述整数网格中的稳定内容。连续移动、独立生命周期和面向特定玩家发送的行为，更适合放在活动对象上。

| 类型 | 主要职责 | 生命周期 |
| --- | --- | --- |
| [ServerActiveObject](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/serveractiveobject.cpp) | 服务端活动对象的共同接口 | 由服务端环境和对象管理器维护 |
| [PlayerSAO](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/player_sao.cpp) 与 [RemotePlayer](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/remoteplayer.cpp) | 玩家在活动世界中的对象行为，以及玩家相关资料 | 随玩家进入、退出和保存流程变化 |
| [LuaEntitySAO](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/luaentity_sao.cpp#L108) | 将 Lua 实体行为接到 C++ 活动对象系统 | 激活、更新、暂存或移除 |
| [StaticObject](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/staticobject.cpp) | 表示可存储的对象状态 | 与相应地图块关联，适合不持续模拟的阶段 |
| [客户端对象](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/content_cao.cpp) | 解释服务器对象消息，维护客户端表现 | 进入当前客户端的观察范围时创建，离开时移除 |

### 三套相互独立的问题

1. **对象是否参与模拟？** 服务端环境检查活动范围和对象状态，处理 [远处对象停用](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L1640)。可保存实体有 [getStaticData](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/luaentity_sao.cpp#L304) 和 [重新激活](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L1570) 的路径。
2. **某位玩家是否应该收到它？** [SendActiveObjectRemoveAdd](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L2244) 针对每个客户端计算新增和移除。观察者限制会影响这一结果。
3. **客户端如何表现？** [对象增删处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L422) 和 [对象消息处理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/clientpackethandler.cpp#L466) 分开工作。客户端可以不再认识某个仍在服务器活动的对象。

[DevTest 的观察者示例](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/testentities/observers.lua#L10) 创建一个 `static_save = false` 的测试实体。触发 [on_punch](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/testentities/observers.lua#L23) 后，它收集当前在线玩家的名字，排除触发者，再设置观察者集合，并读回集合做检查。

这个例子有两个值得验证的细节。甲看不见了，乙仍然可能看见，因此不能把甲客户端收到的对象移除理解为全局销毁。名单还是设置当时的在线玩家快照，如果希望之后加入的丙也能看到，模组需要定义怎样更新名单。

### 玩家移动又是另一条路径

[LocalPlayer](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/localplayer.cpp#L535) 响应本地控制，[Client::sendPlayerPos](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/client/client.cpp#L1433) 发送位置相关状态，服务端 [处理玩家位置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L432) 并在相应条件下 [发送位置纠正](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L502)。这条路径与服务器决定箱子库存可以同时存在。评估权威性时，应分开讨论位置来源、交互是否允许、库存如何修改和哪个结果对其他玩家生效。

## 从方块到掉落实体

引擎内置的 [falling.lua](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua) 提供了另一个很适合学习的案例。同一份内容在静止时使用节点，在下落时使用实体，落稳后再写回节点。这样普通地形无需持续承担实体更新成本。

```mermaid
flowchart TD
    Edit["放置、挖掘或敲击"] --> Check["检查附近支撑关系"]
    Check --> Fall{"节点需要掉落？"}
    Fall -->|否| Stay["保留普通节点"]
    Fall -->|是| Spawn["尝试创建掉落实体"]
    Spawn --> Ok{"对象创建成功？"}
    Ok -->|否| Stay
    Ok -->|是| Copy["保存节点参数与元数据"]
    Copy --> Remove["移除原位置节点"]
    Remove --> Step["活动实体持续运动"]
    Step --> Land{"满足落地放置条件？"}
    Land -->|正常落地| Restore["写回节点并恢复元数据"]
    Restore --> Check
    Land -->|仍在空中| Step
```

| 阶段 | 源码位置 | 关键细节 |
| --- | --- | --- |
| 发现变化 | [注册全局回调](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L559) | 多种交互都能触发附近掉落检查 |
| 转换表示 | [convert_to_falling_node](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L333) | 先尝试创建实体，失败时提前返回，避免先删除原有内容 |
| 携带状态 | [读取原节点和元数据](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L338) | 传给活动实体后再移除原位置节点 |
| 运动与恢复 | [实体静态数据](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L145) 和 [on_step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L236) | 在运动期间由实体处理自己的状态 |
| 落地 | [try_place](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L167) 和 [写回节点](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L221) | 正常放置时恢复元数据，并再次检查附近支撑关系 |

图只画普通成功落地和继续下落两条路径。目标位置被占用、节点定义缺失或遇到特殊材料时，应继续阅读 `try_place` 的其他分支。设计类似系统时，最需要明确的是转换过程中由谁持有原数据、何时删除旧表示，以及失败时是否还能恢复。

## 断线与恢复

### 连接、角色和世界分别结束

```mermaid
flowchart TD
    Lost["玩家连接断开"] --> Leave["服务端处理离开事件"]
    Leave --> Session["结束旧连接和玩家关联"]
    Leave --> Area{"还有其他活动来源？"}
    Area -->|有| Continue["该区域继续模拟"]
    Area -->|无| Sleep["可停用并在以后卸载"]
    Session --> Login["重新连接与加载角色"]
    Login --> Sync["重新建立地图和对象可见关系"]
    Continue --> Sync
    Sleep --> Sync
```

[Server::DeleteClient](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L3190) 的离开路径会通知其他连接，调用 [on_leaveplayer 与 disconnected](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L3224)。如果乙还站在山谷里，甲离线后乙仍能操作箱子。甲重新上线时应该根据当前服务器状态重新建立观察关系，旧客户端最后一帧无法代表这段时间发生的变化。

| 情况 | 可以依赖的状态 | 需要重新建立或核对的状态 |
| --- | --- | --- |
| 玩家断线，专服仍运行 | 服务器当前地图、其他玩家和仍在活动的对象 | 新连接的块发送进度、对象集合、当前角色库存和界面 |
| 区域停用后再次激活 | 当前缓存或已保存的块、时间戳、必要的实体状态 | 活动对象、适用的 LBM 和计时器 |
| 正常停服后启动 | 已完成保存的世界、玩家、环境与模组数据 | 运行时定义、连接、任务队列、可见关系和网格 |
| 异常中断后启动 | 各存储后端实际完成的写入 | 未完成操作、不同存储时间点的差异和可能需要核对的资产 |

### 什么动作可以重试

重新请求一块地形，是向服务器索取当前结果。重新执行一次从箱子到背包的转移，则可能再次改变库存。若开发独立的跨服交易或发奖功能，建议给一次业务操作分配可持久识别的编号，允许查询此前结果。结果未知时先核对，再决定是否重试。这是更高一致性要求下的设计建议。

## 持久化与恢复

### 世界目录和存储分工

世界目录对应一份可恢复的运行数据。下表中的数据库文件名以 [SQLite 文件命名逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L114) 为例，实际选用的后端应以该世界配置为准。模板、纹理与模组源码还需单独保存版本信息。

| 数据或文件 | 负责保存什么 | 关键入口 |
| --- | --- | --- |
| `world.mt` | 世界关联的游戏、存储与模组选项等 | [世界选择](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/content/subgames.cpp#L288) · [模组选择](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/mods.cpp#L26) |
| `map_meta.txt` | 地图生成配置和种子等参数 | [服务端地图初始化](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L61) |
| `env_meta.txt` | 游戏时间、日内时间、天数、LBM 引入时间等 | [ServerEnvironment::saveMeta](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L438) |
| `map.sqlite` | 按块坐标保存的地图内容，包括节点和相应元数据 | [MapDatabase](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database.h#L27) · [SQLite 地图实现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L213) |
| `players.sqlite` | 玩家状态和背包等 | [PlayerDatabase](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database.h#L45) · [保存玩家](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L479) |
| `auth.sqlite` | 账号认证相关记录与权限等 | [AuthDatabase](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database.h#L65) · [认证后端](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L649) |
| `mod_storage.sqlite` | 按模组名称区分的键值数据 | [ModStorageDatabase](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database.h#L78) · [写入记录](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L921) |
| `worldmods/` | 这份世界专用的模组代码与资源 | [世界模组发现](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/mods.cpp#L22) |

数据库实现可以替换，但需要分别核对支持的接口。例如 [地图后端选择](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L622) 和 [模组存储后端选择](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L4507) 各自有实现列表。不能因为某后端支持地图，就认为它同时实现玩家、认证和模组存储。

### 地图块是怎样保存的

1. 节点、元数据、对象等发生变化后，相关块带有修改状态。以 [元数据事件](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1053) 为例，即使无需把私有变更发送给其他客户端，块仍可被标为需要保存。
2. [ServerMap::save](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L531) 遍历驻留块，检查修改级别，在遇到第一块需要写入的数据时开启一批保存，随后结束这一批次。
3. [MapBlock::serialize](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L388) 将块内容序列化。磁盘路径会准备 [名称与内容 ID 映射](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L417)，加载时有 [节点 ID 修正逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L581)。模组应把稳定名称视为长期标识，避免把某次启动得到的数字 ID 当成永久编号。
4. [序列化的磁盘专用分支](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L465) 包括静态对象和节点计时器。网络块数据与磁盘块数据服务的目标不同，发送给客户端的内容不足以替代世界备份。

### 回到那 10 件物品

```mermaid
flowchart TD
    Move["服务器完成一次库存移动"] --> Chest["箱子列表增加 10"]
    Move --> Bag["玩家背包减少 10"]
    Chest --> Meta["节点元数据修改事件"]
    Meta --> Block["标记地图块待保存"]
    Block --> MapDB[("地图数据")]
    Bag --> Dirty["标记玩家数据变化"]
    Dirty --> PlayerDB[("玩家数据")]
    Chest --> Notice["客户端收到状态变化"]
    Bag --> Notice
```

[库存管理器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/serverinventorymgr.cpp#L56) 对玩家库存设置修改标志，对节点库存派发元数据变更事件。主循环的 [地图和玩家保存](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1133) 分开调用，[模组存储](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L884) 还有自己的提交节奏。仅沿这条路径，无法把“甲看见物品已经存进去”当成多个后端已经共同提交的保证。

假设初始背包为 24 件，箱子为空，只发生一次存入 10 件的操作。下面是用于审查一致性的恢复推演，列出独立快照组合的含义，不代表已经在该版本复现故障。

| 恢复出的背包 | 恢复出的箱子 | 总数 | 判断 |
| --- | --- | --- | --- |
| 24 | 0 | 24 | 操作前的完整状态 |
| 14 | 10 | 24 | 操作后的完整状态 |
| 24 | 10 | 34 | 新旧记录混合，物品重复 |
| 14 | 0 | 14 | 新旧记录混合，物品缺失 |

若使用这类架构设计高价值经济系统，应优先让同一业务操作的资产变化处于共同提交边界。无法共用事务时，需要补充可恢复的操作记录、重复处理保护和核对逻辑。缩短周期保存间隔能改变风险窗口，无法单独证明跨存储一致性。

## 配置与版本升级

### 参数之间怎样相互影响

| 目标 | 优先检查 | 同时观察 |
| --- | --- | --- |
| 降低玩家交互延迟 | [dedicated_server_step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L496) 和每轮实际耗时 | 若普通更新已经超时，单纯调小间隔会缩减剩余收包预算 |
| 看得更远 | [max_block_send_distance](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L477) 和客户端绘制条件 | 远处块生成量、带宽、网格队列和客户端内存 |
| 让更多机器或生物持续活动 | [active_block_range](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L476) 与对象自身条件 | ABM 扫描量、计时器和活动对象处理耗时 |
| 改善快速探索体验 | [Emerge 队列和线程选项](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L506) | 磁盘读取、生成计算、合并等待、每个客户端的在途数量 |
| 减少内存驻留 | [服务端卸载时间](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L486) 与 [客户端缓存上限](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L116) | 反复穿越边界时的读盘、重新发送和重新生成网格 |
| 缩短保存窗口 | [server_map_save_interval](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/defaultsettings.cpp#L488) | 写入频率、单次写入量、数据库延迟和保存尖峰 |

配置名相同不代表读取时机相同。部分值在初始化时转换成缓存，部分值在运行期间读取。例如 [服务端初始化末段](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L598) 会缓存部分设置，[模组存储定时逻辑](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L884) 则会重新读取保存间隔。判断一项配置能否在线改变，应检查读取代码、缓存刷新和正在运行的任务。

### 老世界怎样升级

以箱子从 32 格扩到 48 格为例。只改 `on_construct` 能影响今后创建的箱子，历史箱子的列表已经保存在地图元数据中。一个可行的模组升级方案如下。

1. 新箱子直接按新结构创建，写入版本标记。
2. 为旧箱子注册具有稳定名称的 LBM。读取现有版本和列表，在保留原物品的前提下扩容，并更新界面描述。
3. 迁移成功后更新版本。已经完成的节点再次执行检查时应保持不变。若以后缩小容量，需要先处理多出的物品。
4. 分别测试空箱、满箱、边界块、长期未访问区域和再次加载。区分“首次访问时迁移”与“发布当天所有区域已经升级”。
5. 如果要求离线区域立即完成迁移，应设计独立的离线处理和验证流程。升级前保留能一起回退的世界数据和内容版本。

[LBM 的引入时间规则](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md#L10779) 会影响哪些块会被处理。使用相同 LBM 名称修改历史代码，不应直接假设所有已经访问过的旧块都会自动重新执行它。

## 部署与扩容

### 先识别压力属于哪里

| 场景 | 首先增加的工作 | 可以优先尝试的方向 |
| --- | --- | --- |
| 多位玩家聚在已生成的城镇 | 观察者关系、对象消息、交互和脚本 | 减少不必要的对象广播与全局扫描，观察最耗时的回调 |
| 玩家向不同方向持续探索 | 不重叠的 Emerge 请求、生成和块传输 | 预生成常用区域、控制请求距离，按瓶颈调整生成资源 |
| 大范围建造或液体变化 | 邻块修改、光照、事件合并、网格重建和保存 | 评估批量编辑接口，限制同一轮的大规模修改 |
| 只有个别玩家画面不流畅 | 本机网格构建、可见对象、绘制和资源占用 | 分离服务器耗时、收块时间、网格耗时和客户端帧耗时 |

假设在相同时间窗中，甲与乙各需要 100 块地形，其中 70 块重叠。按坐标并集计算，世界侧只有 130 个不同目标块。若双方都没有缓存，传输侧仍各有 100 份需求。再假设每份压缩后的有效载荷平均 8 KiB，则两位玩家合计约 1.56 MiB，未计协议开销、重传和额外变化。实际生成按块组完成，130 个目标块并不代表 130 次生成调用。

### 从一台专服走向多个世界

```mermaid
flowchart TD
    Players["玩家选择世界"] --> A["专服进程甲"]
    Players --> B["专服进程乙"]
    Version["受控的游戏与模组版本"] --> A
    Version --> B
    A --> DB1[("世界甲的数据")]
    B --> DB2[("世界乙的数据")]
    A -.-> Metrics["集中指标与日志"]
    B -.-> Metrics
```

上图是独立世界的部署建议。多个世界可以分别部署和扩容，天然形成故障隔离边界。单一世界内的热点区域仍然由它所在的世界处理。增加第二台独立世界服务器不会自动降低第一台机器上某座城镇的脚本耗时。

若要让一张连续地图跨多个进程，需要另外设计区域所有权、边界变动的顺序、实体迁移、跨区观察、玩家转移与崩溃恢复。尤其要处理液体跨界、光照跨界和一项操作同时修改两侧地形的情况。把多个进程指向同一份可写存档无法替代这些协作机制。

### 平滑停机和发布

[正常关闭路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L388) 可看到停止生成线程、调用关闭钩子、保存玩家、处理离线、停用对象和保存环境信息。[ServerMap 析构](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L143) 在允许保存时还会按卸载级别写入变化。

建议发布时先停止新连接，给现有玩家留出退出时间，使用正常关闭流程，确认保存结束后对整份世界与外置存储做一致备份。再用副本验证新版本的进入世界、库存、旧节点迁移和重启恢复。发布失败时同时检查二进制、模组代码和已经改变的数据结构。

## 信任边界与故障隔离

| 边界 | 容易做出的错误假设 | 设计时应检查什么 |
| --- | --- | --- |
| 客户端到服务器 | 玩家界面显示可操作，因此请求必然有效 | 当前玩家、实时目标、交互规则、库存许可和当前数量 |
| Lua 回调到核心 | 回调只是一个通知，不会改变其他对象 | 回调返回时重新确认原有节点、列表和实体是否仍有效 |
| 生成线程到世界 | 后台计算不占用世界更新时间 | 回写锁、共享环境脚本、失败后任务的完成状态 |
| 模组到整个世界 | 独立目录可以隔离运行故障 | 同一世界中同步回调的等待、错误传播和数据副作用 |
| 进程到存储 | 已经通知客户端就能保证重启恢复 | 写入结果、不同数据的保存批次、备份与恢复核对 |

[ServerThread 的异常路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L163) 可以把 Lua 或模组错误转换为异步致命错误，[Server::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L654) 随后进行处理。[生成回调出错时](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L749) 也能看到错误上报和取消生成的路径。这些代码说明，独立模组便于开发与发布，运行时仍可能影响同一个世界的所有玩家。

如果模组要调用外部排行榜或分析服务，建议把非关键请求放入有上限的待处理队列，设置超时和失败处理。只有在确实依赖返回结果时才等待它。若外部服务负责唯一资产归属，服务不可用时应保留可核对的待处理状态，避免先发放再猜测结果。

## 性能与故障定位

### 一条请求要记录哪些时间

进入新区域时，可以按同一个世界、块坐标和连接关联以下事件。跨机器计算单向延迟前要考虑时钟差，优先在同一进程内计算各段耗时。

| 阶段 | 推荐记录 | 可以区分的问题 |
| --- | --- | --- |
| 服务端选块 | 首次需要、尝试入队、队列拒绝、是否已有缓存 | 是扫描没有选中，还是无法安排加载 |
| 生成与加载 | 排队、读库、生成、生成脚本、合并 | 是存储慢、算法慢，还是共享环境长时间繁忙 |
| 分发与确认 | 发送时间、字节数、在途量、收到确认时间 | 块还没发出，还是发送后长期未确认 |
| 客户端处理 | 反序列化、网格排队、构建结束、首次进入绘制列表 | 数据已到却迟迟看不到地形的具体原因 |
| 世界一致性 | 节点、双方库存、保存批次、重启后恢复值 | 交互错误、同步错误与持久化错误 |

### 一组可重复的验证场景

以下是隔离测试世界中的验证设计。先固定游戏版本、模组、种子和玩家路线，每次只改变需要验证的变量。表中给出观察目标，未声称已经执行测试。

| 场景 | 操作与对照 | 观察或验收条件 |
| --- | --- | --- |
| 本地与独立专服 | 对同一份初始存档副本执行相同箱子操作 | 最终物品数量一致，单独解释暂停和显示时序差异 |
| 地图缓存 | 同一路线第一次探索、返回、重新启动后再进入 | 区分新生成、内存命中和磁盘加载 |
| 负坐标与边界 | 分别在 -17、-16、-1、0、15、16 位置放置和挖掘 | 两侧客户端节点和邻接面一致，重新加载后位置不偏移 |
| 两人争取最后一件物品 | 两名玩家同时请求取出唯一物品 | 箱子与两人背包总数守恒，只有一方真正获得 |
| 放置预测不一致 | 一名玩家提前改变另一人的目标位置 | 观察服务器实际节点和双方最后的地图值，记录纠正时间 |
| 活动边界 | 所有玩家离开机器区域，再由一人返回 | 对照时间戳、计时器、生产规则和是否有强制加载 |
| 对象观察者 | 甲乙在线时触发排除甲，随后丙进入 | 区分已有名单与新连接，验证观察集合和存活状态相互独立 |
| 正常停机与异常中断 | 使用可恢复的隔离副本，分别比较保存前后状态 | 核对玩家、地图、元数据和模组记录，明确可丢失窗口 |

做性能对照时，应同时汇报稳定阶段与最慢阶段，例如世界步耗时的中位数和第 95、99 百分位，地图任务排队时长、每位玩家的发送字节及网格积压。平均在线人数相同，不代表玩家分布、探索速度和可见对象数量相同。

## 与前三篇对照

| 设计问题 | 其他三篇的观察角度 | Luanti 给出的补充 |
| --- | --- | --- |
| 谁决定游戏结果 | [Dedicated Server 的状态归属](Dedicated-Server.md#状态归属) | 单机也能运行相同服务端规则，同时保留本地输入和节点预测 |
| 世界怎样分区 | [TrinityCore 的地图与空间分区](TrinityCore.md#地图与空间分区) | 地形本身可以被玩家长期改写，地图块还承担生成、保存和按连接流送 |
| 模块怎样加入游戏 | [AzerothCore 模块装配](AzerothCore.md#模块如何装配) | 游戏通过注册定义、脚本回调、媒体和内置行为组合，调用方向跨越 C++ 与 Lua |
| 玩家离开后保留什么 | [TrinityCore 的副本恢复](TrinityCore.md#副本选择与恢复) | 既要恢复玩法事实，还要恢复大量位置上的地形修改和元数据 |
| 何时需要独立对象 | [AzerothCore 的对象模型](AzerothCore.md#对象模型与生命周期) | 静止内容可以是节点，临时活动时再切换为实体 |

如果只保留三个结论，优先记住以下设计判断。

1. **按状态变化方式选择表示。** 大部分静态内容共享定义，只有需要独立运动和持续行为的内容才承担活动对象的成本。
2. **把模拟范围、发送范围、绘制范围拆开。** 同一块地可以被看见，却无需持续执行所有玩法。
3. **精确定义一次操作什么时候算完成。** 规则通过、内存提交、客户端显示、持久化成功各有自己的证据。

## 学习与实现顺序

如果要独立实现一套类似架构，可以沿下面的顺序逐层验证。每一步只增加一种核心能力，使问题足够小，便于确认哪一层引入了错误。

| 阶段 | 实现范围 | 完成标志与对照源码 |
| --- | --- | --- |
| 1. 表示世界 | 节点定义、块坐标、局部索引、读写和序列化 | 负坐标与块边界往返一致，对照 [MapBlock 测试](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapblock.cpp) |
| 2. 建立权威世界 | 独立更新循环、单个客户端交互、服务端裁决 | 本地启动与独立进程在相同规则下得到相同地图结果，对照 [ServerThread](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L118) |
| 3. 按需加载 | 缓存、存储读取、受限队列、生成和合并 | 两名玩家需要同一区域时共享工作，已有修改不被旧结果覆盖，对照 [Emerge](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L547) |
| 4. 增量同步 | 按连接选块、确认、失效、节点更新和网格刷新 | 一名玩家离开再回来，仍能看到其间发生的修改，对照 [RemoteClient](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L413) |
| 5. 接入玩法 | 注册表、生命周期、库存许可与结果回调 | 用 [DevTest 箱子](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua) 跑通限制数量、部分移动和禁止挖掘 |
| 6. 控制模拟成本 | 活动区域、计时器、实体激活与停用 | 用 [掉落方块](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/builtin/game/falling.lua#L333) 解释静态与动态之间怎样转交状态 |
| 7. 恢复与运维 | 保存批次、迁移、崩溃核对、性能指标 | 重启后核对地图与玩家资产，能判断瓶颈发生在哪一段 |

## 参考与版本

- [Luanti 固定提交](https://github.com/luanti-org/luanti/commit/b9f2853b39cef24b8c10b419a831c2819728486d) 与 [源码目录](https://github.com/luanti-org/luanti/tree/b9f2853b39cef24b8c10b419a831c2819728486d)。本文行号链接均固定到这一提交。
- [同版本 Lua API](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/doc/lua_api.md) 和 [示例配置](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/minetest.conf.example)。核对回调时机、参数、默认设置与限制时优先使用同版本资料。
- [官方引擎结构说明](https://docs.luanti.org/for-engine-devs/structure/) 提供术语与整体背景。具体线程、目录和调用顺序以本文固定版本为准。
- [Development Test 游戏说明](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/game.conf)、[箱子模组](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/chest/chest.lua) 与 [观察者样例](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/games/devtest/mods/testentities/observers.lua) 用于解释实际协作关系。

本文依据源码静态分析整理。部署、分布式扩展、跨存储一致性加强方案和验证场景属于设计建议。文中数字为源码中的配置值、测试模组规则或明确标注的算例，未进行实际开服、故障注入或性能压测。

[返回学习目录](README.md) · [Dedicated Server](Dedicated-Server.md) · [TrinityCore](TrinityCore.md) · [AzerothCore](AzerothCore.md)
