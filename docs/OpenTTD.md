# OpenTTD 运输经营模拟游戏详细设计

**一条铁路建好以后，谁让列车动起来，谁决定煤往哪里去，公司何时收到运费？** 这三个问题分别涉及车辆运行、货流分配和经济结算。把它们拆开，就能理解 OpenTTD 如何让多家运输公司在同一张地图上长期经营，以及为什么联机时各台机器能算出相同的结果。

本文以 [OpenTTD 官方仓库](https://github.com/OpenTTD/OpenTTD) 的 [源码版本 2630900](https://github.com/OpenTTD/OpenTTD/tree/2630900f338edbdf0c17ea8f762d7c4d76f021d5) 为准。正文中的源码链接固定到这次提交。图按职责和时序重画，设计动机是从实现推导出的解释。算例、故障实验和文末的实现顺序用于学习，不代表上游的测试结果或开发历史。

## 阅读路线

| 想解决的问题 | 建议顺序 |
| --- | --- |
| 先把系统分成哪些部分 | [设计目标与初衷](#设计目标与初衷) · [整体架构](#整体架构) · [目录结构](#目录结构) · [状态归属](#状态归属) · [模块协作](#模块协作) |
| 一张地图如何运行起来 | [启动与世界创建](#启动与世界创建) · [模拟主循环](#模拟主循环) · [地图与地块更新](#地图与地块更新) |
| 一个建设操作何时生效 | [一次铺轨如何生效](#一次铺轨如何生效) · [两家公司同时铺轨](#两家公司同时铺轨) |
| 列车如何到达有货的站 | [订单与车辆生命周期](#订单与车辆生命周期) · [寻路与铁路通行](#寻路与铁路通行) · [产业与车站](#产业与车站) |
| 货物如何交付并产生收入 | [一车煤的完整路径](#一车煤的完整路径) · [收入与中转结算](#收入与中转结算) |
| 谁决定货物要不要换乘 | [货运网络与自动分配](#货运网络与自动分配) · [后台计算与线程边界](#后台计算与线程边界) |
| 多人怎样维持同一局游戏 | [多人命令同步](#多人命令同步) · [中途加入与断线恢复](#中途加入与断线恢复) · [确定性与失步诊断](#确定性与失步诊断) |
| 如何保存、扩展和运行 | [存档与世界恢复](#存档与世界恢复) · [脚本与内容扩展](#脚本与内容扩展) · [专用服务器与运行维护](#专用服务器与运行维护) |
| 如何测量与验证设计 | [性能瓶颈与扩展边界](#性能瓶颈与扩展边界) · [验证与故障实验](#验证与故障实验) · [从零理解这套设计](#从零理解这套设计) · [参考与版本](#参考与版本) |

## 设计目标与初衷

OpenTTD 是一款开源运输经营模拟游戏。玩家经营公司，修建基础设施，安排车辆，在城镇和产业之间提供运输服务。铁路、公路、水运和航空可以接力完成同一批货物的运输。单机、带界面的联机主机和无界面的专用服务器都要运行这套规则。

先设想一局温带地图上的游戏。煤矿旁有 A 站，发电厂旁有 B 站。甲公司修建铁路并安排一列运煤车，乙公司也想在两站之间铺轨。后来甲公司把线路拆成两段，在 C 站转运。下面五个问题决定了系统边界。

| 玩家遇到的问题 | 设计要求 | 源码中的做法 | 代价 |
| --- | --- | --- | --- |
| 两家公司都选中了同一格，谁能建成 | 全体按同一顺序处理有限资源 | 命令携带公司与参数，联机由服务器安排执行帧 | 点击到确认有等待，估价可能失效 |
| 玩家把镜头移走，列车还要继续行驶 | 模拟独立于窗口和绘制 | 地图、对象池、计时器和世界循环持续运行 | 看不见的区域仍消耗计算资源 |
| 轨道铺通了，煤为什么没有到厂 | 区分可通行、有人提供服务、有货愿意走 | 地块连接、车辆订单、车站货流分别建模 | 排障要顺着三层关系检查 |
| 中转后两辆车都显示收入，公司应该收几次钱 | 区分车辆贡献和公司现金 | 货包保留历史分摊，最终交付时结算 | 车辆报表和现金变化口径不同 |
| 运行几十年后朋友才加入 | 能恢复一个继续演算的世界 | 加载同一存档，接上已排队命令，追赶服务器 | 版本、内容和确定性都影响兼容性 |

最重要的选择是**把世界演进放在各端一致的模拟中，把多人操作的排序权交给服务器**。一千辆车朝不同方向行驶，只要没有新的玩家操作，它们也能在各端继续前进。节省的是持续发送每辆车位置的流量，付出的是每个参与端都要承担世界模拟的计算量。

参考 [项目定位与玩法](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/README.md) · [游戏循环入口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1322) · [多人循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network.cpp#L1128)

## 整体架构

从部署角度看，主机和客户端各有一份运行中的世界。甲、乙看见的窗口、选区和语言可以不同，但两人必须对同一模拟时刻的轨道归属和公司余额达成一致。

```mermaid
flowchart TD
    A[甲的操作界面] -->|提交命令| S[服务器接收与排序]
    B[乙的操作界面] -->|提交命令| S
    AI[服务器上的脚本] -->|发起经营操作| S
    S --> Q[带执行帧的命令序列]
    Q --> H[服务器世界]
    Q --> X[甲的本地世界]
    Q --> Y[乙的本地世界]
    H -->|加入时保存| M[世界存档]
    M -->|建立起点| N[新客户端]
    Q -->|补齐后续命令| N
    X --> V[甲的视口]
    Y --> W[乙的视口]
```

图中命令序列是逻辑上的统一顺序，实际由多条网络发送队列和本地执行队列承载。服务器无需等两人的屏幕都画完才进入下一帧。慢客户端可以追赶，超出允许范围时连接管理会介入。

再把一份世界展开。模块之间主要通过 C++ 直接调用、对象 ID、命令分派和周期回调协作。图中的方框都可以在同一进程里工作。

```mermaid
flowchart TD
    I[本地操作或网络回放] --> C[命令检查与执行]
    C --> T[地图及设施]
    C --> O[车辆及订单]
    C --> F[公司账本]
    K[模拟时钟] --> L[地块和产业更新]
    K --> V[车辆运行]
    L --> S[车站和货包]
    O --> V
    T --> P[寻路和区间预约]
    P --> V
    V <-->|装卸| S
    V --> G[站间服务图]
    G -->|下一跳分配| S
    S -->|交付| E[经济结算]
    E --> F
```

读图时要分清两种写入来源。一种是离散决策，例如修轨、买车、设订单。另一种是既有规则的自然结果，例如车头驶入下一格、货物变老、产业生产。前者适合记录和排序，后者可以由模拟逐步推导。界面刷新、缓存重建和存档横跨多个模块，图中省略了这些依赖。

## 目录结构

上游把大量领域实现直接放在 `src/` 根部。先从[顶层构建入口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/CMakeLists.txt)和[源码构建清单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/CMakeLists.txt)判断哪些是真实目录，再按文件族找玩法。下表覆盖核心运行、扩展和工程支持目录。

| 路径 | 作用 | 推荐阅读入口 |
| --- | --- | --- |
| `docs/` | 联机、服务器运行及问题诊断 | [多人手册](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/multiplayer.md) · [失步诊断](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/desync.md) |
| `bin/` | 随程序组织的 AI 与整局脚本支持文件 | [子目录清单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/bin/CMakeLists.txt) |
| `cmake/` | 构建模块、版本识别与生成脚本 | [版本识别](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/cmake/scripts/FindVersion.cmake) |
| `media/` | 基础资源、程序图标和桌面集成文件 | [资源构建](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/media/CMakeLists.txt) |
| `os/` | 平台专用的构建与打包文件，例如 Windows 清单 | [平台构建入口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/CMakeLists.txt#L253) |
| `regression/` | 组织固定配置与回归场景，涵盖车站列表、整局脚本等 | [回归目标](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/regression/CMakeLists.txt) |
| `src/` | 启动、模式切换、地图、经济、交通工具、命令和多数游戏窗口 | [openttd.cpp](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp) · [command.cpp](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command.cpp) |
| `src/core/` | 对象池、随机数等通用基础类型 | [池模板](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/core/pool_type.hpp) · [随机数接口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/core/random_func.hpp) |
| `src/timer/` | 按模拟步、日历、经济日期等触发回调 | [游戏步](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_tick.h) · [经济时间](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_economy.cpp) |
| `src/pathfinder/`、`yapf/` 子目录 | 把路网、交通方式、代价和目标组合成搜索问题 | [搜索框架](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pathfinder/yapf/yapf_base.hpp) · [铁路](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pathfinder/yapf/yapf_rail.cpp) · [公路](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pathfinder/yapf/yapf_road.cpp) |
| `src/linkgraph/` | 记录站间服务，估算需求、分配流量、安排重算 | [图结构](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraph.h) · [任务调度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp) |
| `src/network/` | 加入游戏、分配命令、帧控制、服务器发现与管理 | [游戏网络循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network.cpp) · [命令队列](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp) |
| `src/network/core/` | 游戏连接的包类型、收发分派及底层传输 | [游戏协议](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/core/tcp_game.h) · [TCP](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/core/tcp.cpp) |
| `src/saveload/` | 存档格式、各模块的区块处理器、装载后迁移 | [保存与读取](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/saveload.cpp) · [版本迁移](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/afterload.cpp) |
| `src/saveload/compat/` | 描述旧版字段布局，使当前读取器能解释历史数据 | [旧车辆字段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/compat/vehicle_sl_compat.h) |
| `src/ai/`、`src/game/` | 分别管理经营公司的 AI 和影响整局规则的 Game Script | [AI 调度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/ai/ai_core.cpp) · [整局脚本调度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/game/game_core.cpp) |
| `src/script/`、`src/script/api/` | 脚本执行、挂起恢复、查询与命令接口 | [脚本实例](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/script/script_instance.cpp) · [道路接口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/script/api/script_road.cpp) |
| `src/newgrf/` 与根部 `newgrf*.cpp` | 内容包处理和领域回调，改变车辆、产业等规格 | [加载流程](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/newgrf.cpp) · [车辆](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/newgrf_engine.cpp) · [产业](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/newgrf_industries.cpp) |
| `src/widgets/`、`src/lang/`、`src/strgen/` | 窗口控件标识、翻译文本、字符串生成工具 | 从[铁路工具栏](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_gui.cpp#L444)追踪控件和字符串编号 |
| `src/video/`、`src/blitter/` | 平台事件循环和像素绘制，专用服务器也在此提供运行入口 | [专用驱动](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/video/dedicated_v.cpp) · [像素绘制](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/blitter/32bpp_anim.cpp) |
| `src/spriteloader/`、`src/fontcache/`、`src/sound/`、`src/music/` | 图像资源、字体缓存、音效与音乐输出 | 结合[视口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/viewport.cpp)和[外层循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1377)阅读 |
| `src/settingsgen/`、`src/table/` | 设置代码生成、各类静态定义与表数据 | [设置实现](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/settings.cpp) · [设置类型](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/settings_type.h) |
| `src/os/`、`src/3rdparty/`、`src/misc/` | 平台适配、随仓库构建的第三方实现和辅助文件 | [子目录注册](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/CMakeLists.txt#L9) |
| `src/tests/` | 单元测试程序及测试用例 | [测试构建清单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tests/CMakeLists.txt) |

### 从文件名找到模块内部

以修铁路和建站为例。读一个新领域时，按“数据、读取、改动、交互、保存”的顺序查，能避免一开始就陷入很长的窗口事件函数。

| 文件习惯 | 主要回答的问题 | 例子 |
| --- | --- | --- |
| `*_type.h`、`*_base.h` 或领域头文件 | 哪些字段跟着对象活多久 | [公司](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/company_base.h) · [车站](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_base.h) · [车辆](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle_base.h) |
| `*_map.h`、`*_func.h` | 怎么解释某一格，怎么取得关联对象 | [地块](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tile_map.h) · [站点地块](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_map.h) · [地图访问](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/map_func.h) |
| `*_cmd.h`、`*_cmd.cpp` | 哪些动作可以提交，规则怎样改变状态 | [铁路命令映射](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.h#L30) · [建站规则](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_cmd.cpp#L1433) |
| `*_gui.cpp` | 如何把选择、拖动、方向等参数交给命令层 | [铁路交互](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_gui.cpp#L110) · [公路交互](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/road_gui.cpp) |
| `saveload/*_sl.cpp` | 什么要保存，怎么重建引用 | [车站](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/station_sl.cpp) · [订单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/order_sl.cpp) |

后缀只是导航线索。`train_cmd.cpp` 还实现了列车运动，`station_cmd.cpp` 还负责车站周期更新。只搜索命令注册表会漏掉大量自动演进的规则。

## 状态归属

甲把一列火车开进 A 站时，系统同时需要回答它在哪一格、下一站去哪、带了多少煤、哪家公司承担成本。把这些字段全挂在地图格上，移动一次就要复制整套经营信息。OpenTTD 把高密度地形数据和有独立生命周期的对象分开。

| 状态 | 主要承载者 | 如何关联 | 容易混淆的边界 |
| --- | --- | --- | --- |
| 地形、高度、轨道片段、地块归属 | `TileIndex` 对应的基础与扩展数组 | 由坐标得到索引，再按类型解释 | 一格站台只占车站的一部分 |
| 公司余额、贷款、经营历史 | `Company` | 所有者编号、执行时的公司上下文 | 连接是玩家身份，多个玩家可经营同一家公司 |
| 产业产出、原料和附近车站 | `Industry` | 产业对象及其占用的地块 | 工厂库存和站内待运货物分开 |
| 覆盖区、设施、分货种评分和库存 | `Station`、`GoodsEntry` | 车站 ID、货物类型、图节点 | 站台数量和可接受的货物种类是两个问题 |
| 位置、编组、当前动作、所载货物 | `Vehicle` 及具体交通工具 | 车辆 ID、编组关系和订单引用 | 车头组织整列动作，车厢也有独立的载货信息 |
| 长期行程 | `OrderList`、`Order` | 多辆车可引用共享订单 | 各车仍有自己的当前订单和进度 |
| 货物来源、数量、在途期、中转分摊 | `CargoPacket` | 在车站与车辆的货物列表间转移 | 相同货种不一定能无损合并 |
| 服务能力与分配方案 | `LinkGraph`、`LinkGraphJob`、站点流量表 | 按货种关联车站和下一跳 | 改一段轨道不会立即生成一条货运服务 |
| 镜头、菜单、文字和绘制脏区 | 窗口及视口 | 读取模拟状态，响应失效通知 | 两台客户端可以显示不同区域 |

源码对照 [公司字段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/company_base.h#L88) · [产业数据](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/industry.h#L112) · [站内货物](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_base.h#L168) · [车辆动作与订单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle_base.h#L305) · [货包字段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.h#L45) · [视口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/viewport.cpp)

### 索引和指针各做什么

对象池按类型管理对象并提供索引访问。实际执行时也会保留指针，例如车辆指向订单表。跨越存档、网络传输或后台计算边界时，不能把某个进程的内存地址当成身份。对象还可能已被删除，原来的编号甚至可能再次分配。货流任务回写时会同时检查车站是否存在、所属图和节点是否仍匹配，这是比只检查编号更强的条件。

源码对照 [对象池](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/core/pool_type.hpp) · [订单表](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/order_base.h#L395) · [异步结果的身份检查](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphjob.cpp#L104)

## 模块协作

跟踪一条煤运线从无到有的过程。每一行都有可以独立验证的结果，下一步失败时可以据此回查。

| 阶段 | 发起方 | 协作模块 | 应当观察到的变化 |
| --- | --- | --- | --- |
| 规划 | 铁路工具栏 | 视口、地块查询、命令估价 | 高亮选区、给出报价，地图与余额保持原值 |
| 建造 | 命令执行器 | 轨道、地形、归属、公司、信号 | 轨道写入，相关区间更新，费用记账 |
| 建站 | 车站命令 | 站台地块、车站对象、覆盖与接受度 | 在地图上能从站台查到车站，车站知道周围接收什么 |
| 编组与排班 | 车辆和订单命令 | 车型规格、车库、订单表 | 车头、车厢和 A、B 行程关联起来 |
| 发车 | 车辆周期更新 | 当前订单、轨道连接、寻路、信号与预约 | 选择下一段轨道，或停在当前安全位置等待 |
| 供货 | 产业和车站更新 | 产量、附近各站、服务评分 | 部分产出成为 A 站的等待货包 |
| 装卸 | 车站装卸队列 | 编组、容量、货物列表、订单标记 | 站内数量与车内数量相应变化 |
| 转运或交付 | 货物支付逻辑 | 接受方、运价、车辆贡献、公司账目 | 中转保留历史，终点形成运输收入 |
| 保存 | 存档调度 | 地图、对象池、计时器、货流任务 | 下次可以从这次运输的中间状态继续 |

这里有两个入口值得同时记住。**玩家决定做什么**，先看 [命令模板](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L402)。**没人操作时世界还会做什么**，先看 [StateGameLoop](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1197)。

## 启动与世界创建

`openttd_main` 处理启动选项、配置、内容和驱动初始化。外层循环在合适的时机切换模式。开新局、加载旧局和加入服务器的起始数据不同，进入正常玩法后共用相同的世界更新入口。

```mermaid
flowchart TD
    A[程序启动] --> B[读取配置与选择驱动]
    B --> M{目标模式}
    M -->|新游戏| G[初始化地图与对象池]
    G --> L[地形与城镇]
    L --> I[产业及其他地图对象]
    M -->|读取存档| D[解析世界数据]
    M -->|加入服务器| R[接收网络存档]
    R --> D
    D --> F[修复引用和迁移旧数据]
    I --> W[可运行的世界]
    F --> W
    W --> P{联机运行}
    P -->|是| N[由网络帧驱动]
    P -->|否| S[由本机直接推进]
```

新局生成要先建立地形条件，城镇和产业选址才能依据有效的地块。读档要维持先前的对象关系，重新运行一遍地图生成器会丢掉经营历史。地图种子能帮助复现初始条件，却表达不了第十年甲公司拆了哪座桥、哪些货物已经转过一次车。

对应入口 [程序启动](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L486) · [模式切换](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1005) · [初始化世界](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/misc.cpp#L92) · [地图生成阶段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/genworld.cpp#L122) · [网络加载](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L866)

## 模拟主循环

### 四种时间怎样配合

| 时间 | 用途 | 例子 |
| --- | --- | --- |
| 网络帧 | 规定命令执行位置和客户端可推进的上限 | 同一格的两次铺轨按排定顺序执行 |
| 模拟步 Tick | 推进日常运动和周期工作 | 更新车速、方向、地块、车站 |
| 经济时间 | 驱动经济日、月、年及相关经营逻辑 | 车辆日常处理、货流任务排程 |
| 日历时间 | 表达游戏日期及日期相关规则 | 调节年代推进速度，让车辆继续运行 |

另外还有真实经过时间和显示刷新。窗口一秒绘制多少次，不能推导列车同一秒跨了多少格。该版本普通速度的[目标步长](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/gfx_type.h#L417)是 27 毫秒，经济日累计 [74 步](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_tick.h#L85)，约 1.998 秒。按现实时间计量经济时，经济月按 30 个经济日计算。[视频驱动](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/video/video_driver.hpp#L335)会依据运行速度换算时间间隔。日历进度有独立的累积量，配置允许减慢或冻结日历。暂停、加速、负载、追帧都可能改变真实用时。

源码对照 [经济时间单位](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_economy.h#L16) · [经济日推进](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_economy.cpp#L122) · [日历进度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timer/timer_game_calendar.cpp#L95)

### 正常游戏的一步

```mermaid
flowchart TD
    E[外层 GameLoop] --> M{联机中}
    M -->|是| N[网络层确定可推进的帧]
    N --> C[执行本帧到期命令]
    C --> S[StateGameLoop]
    M -->|否| S
    S --> P{暂停或模态进度}
    P -->|是| R[处理允许的工作后返回]
    P -->|否| T[动画地块与三类计时器]
    T --> L[分批更新地块]
    L --> V[车站装卸与车辆更新]
    V --> W[城镇产业公司及货流调度]
    W --> G[脚本和界面事件]
```

图中展示普通游戏路径。编辑器有独立分支。联机帧已执行命令后，世界更新仍可能遇到暂停而提前返回。因此网络帧号和游戏计时器不能任意替换。普通暂停且没有模态进度时，整局脚本仍有运行机会。

再放大 [CallVehicleTicks](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle.cpp#L988)。函数先处理分摊到这一步的经济日工作，随后遍历车站执行装卸，再遍历车辆执行 `Tick()` 和相关维护。若某列车在本次移动中刚进入车站，它已经错过本轮集中装卸遍历。调试“已经到站，货量还没变”时，应检查下一轮、装卸等待计数和订单限制。

源码顺序 [单机与联机分岔](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1364) · [暂停分支](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1204) · [世界更新顺序](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L1247) · [城镇到货流的调用顺序](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/landscape.cpp#L1729)

## 地图与地块更新

地图像一块按坐标寻址的表格。每格有地形和类型相关的少量字段。铁路格关心轨道方向，车站格还要知道属于哪个站。`Tile` 封装按索引访问的基础数组和扩展数组，类型专用函数决定字段含义。写玩法时应通过相应访问器读取，直接拿某个通用字节当作所有地块的归属会出错。

| 设计 | 如何工作 | 收益和边界 |
| --- | --- | --- |
| 紧凑的数据布局 | `TileBase` 由静态断言固定为 8 字节，扩展区另存 | 大地图成本容易估算，新增字段须考虑所有格子的代价 |
| 坐标和索引转换 | 通过地图尺寸、坐标及偏移取得目标格 | 邻接查询便宜，边缘仍须检查越界与无效格 |
| 按地块类型分派 | `TileTypeProcs` 汇集绘制、更新、查询等操作 | 新地块行为有统一入口，混合设施需要明确谁负责 |
| 分批周期更新 | 用确定性的伪随机顺序轮转地图 | 避免同一步扫描所有地块，某些变化要等该格再次轮到 |
| 即时局部通知 | 铺轨时标记重绘、通知信号与寻路系统 | 影响即时通行的变更不能只等下次周期扫描 |

以 1024 × 1024 地图为例，总计 1,048,576 格，基础数组约 8 MiB，尚未计入扩展数组和对象。该版本的轮转周期是 256 步，每步预算为 4,096 格。`RunTileLoop` 用线性反馈移位寄存器产生可复现的访问顺序，单独处理无法由该序列产生的零号格。存档连当前轮转位置也会保留。

想验证轮转的必要性，可以问一个具体问题。加载后若总从第一格重新扫描，原本下一步应被更新的产业地块就可能延后，随后的产货和车辆装货也可能发生变化。一份能画出同样地图的存档，未必能继续算出同一局游戏。

源码对照 [地图尺寸](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/map_type.h#L36) · [基础与扩展数组](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/map_func.h#L25) · [地块操作表](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tile_cmd.h#L214) · [轮转周期](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/landscape.cpp#L97) · [轮转算法](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/landscape.cpp#L805) · [轮转位置存档](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/misc_sl.cpp#L98)

## 一次铺轨如何生效

玩家在空地上选择一段普通轨道。把这次点击追到底，可以看清 UI、命令、联网和经济四个模块的接口。

```mermaid
sequenceDiagram
    participant U as 铁路工具栏
    participant C as 命令框架
    participant R as 铁路规则
    participant N as 联机调度
    participant W as 地图与公司
    U->>C: 提交地块、铁路类型和方向
    C->>R: 测试调用
    R-->>C: 可行性和费用
    alt 仅估价或检查失败
        C-->>U: 报价或错误原因
    else 联机首次提交
        C->>N: 发送命令参数
        N-->>C: 各端到指定帧回放
        C->>R: 按届时的世界重做测试
        opt 仍满足条件
            C->>R: 带执行标志调用
            R->>W: 写地块并通知相关系统
            C->>W: 处理顶层费用
        end
    else 单机且检查通过
        C->>R: 带执行标志调用
        R->>W: 写地块并通知相关系统
        C->>W: 处理顶层费用
    end
```

### 源码中的五个交接点

1. [铁路工具栏](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_gui.cpp#L110)把鼠标操作转换为 `Commands::BuildRail` 及参数。拖出一段长铁路走 [BuildRailLong](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_gui.cpp#L396)，两者有独立入口。
2. [命令声明](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.h#L32)把单格命令映射到 `CmdBuildSingleRail`，并指定命令类型与标志。实现可据此共用参数编解码和分派逻辑。
3. [Execute](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L402)先以测试标志调用领域函数，检查错误、估价模式和资金。联机首次提交在[发送参数](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L436)后返回，调用者此时不能认定铁路已建成。
4. [网络回放入口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L245)让同一动作再次进入处理流程，避免重复发网。[铁路实现](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.cpp#L425)区分已有铁路、道路交叉和普通地块等情况。普通空地通过检查后，在执行阶段调用 [MakeRailNormal](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.cpp#L585)。
5. [地块更新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.cpp#L597)通知重绘、信号更新缓冲和轨道布局变化。[命令收尾](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command.cpp#L340)处理返回值和公司费用。发起者的提示音或错误消息可以只在自己的界面出现。

### 测试和执行之间的约束

普通命令尽量让测试和执行在同一世界条件下返回一致的成本。测试阶段如果消耗模拟随机数、永久扣款或修改正式库存，就会让一次本地悬停估价影响整局。命令框架专门切换持久存储和城镇评级的测试状态。

这里的测试类似一次试算，无法提供数据库事务那样的通用回滚。`CommandFlag::NoTest` 标记允许测试与执行结果存在差别的情形，框架还要处理追加资金等情况。分析可部分完成的长距离施工，应继续看[多格铺轨实现](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.cpp#L942)，不能直接套用单格成功或失败的假设。

源码对照 [测试准备](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command.cpp#L287) · [估价、资金与联网分支](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command.cpp#L300) · [特殊命令标志](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_type.h#L420) · [执行调用](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L449)

## 两家公司同时铺轨

假设甲、乙都看到地块 T 为空，选择相同位置和方向，且资金充足。服务器本次分发前的 `_frame_counter_max` 为 104，两条命令都赶上本次分发，实际分发顺序为甲、乙。帧号和金额仅用于示例。

| 时点 | 甲公司 | 乙公司 | 各端共同的世界 |
| --- | --- | --- | --- |
| 点击时 | 本地试算需 100 | 本地也试算需 100 | T 仍为空，谁都没扣钱 |
| 服务器收包 | 校验连接与公司 | 校验连接与公司 | 两条命令进入各自的待分发队列 |
| 分发时 | 取得第 105 帧命令序列 | 取得同样的序列 | 服务器本地也排入同序列 |
| 第 105 帧第一个动作 | 满足条件，写入并扣 100 | 本地模拟同样执行甲的动作 | T 的归属变为甲 |
| 第 105 帧第二个动作 | 执行乙的命令检查 | 已有轨道及归属条件导致失败 | T 仍归甲，乙无这笔支出 |
| 本帧继续 | 车辆和地块更新 | 同样推进 | 后续寻路依据同一份新布局 |

**决定胜负的是统一执行顺序。** 服务器会按队列及每帧配额分发，不能从两台电脑上的点击时间推断跨连接的绝对先后。若两条命令跨越了配额或分发边界，就可能落到不同帧，后执行的一条依然要依据新世界检查。

另外，连接、公司、命令三者必须分开。服务器在 [ReceiveClientCommand](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L1107) 检查连接阶段、队列上限、命令权限和所代表公司。新建公司等允许的特殊路径另有条件。命令执行时[临时切换公司上下文](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L276)，执行完再恢复本地公司。这样旁观者也能模拟甲公司的支出，却不会把它记到自己的账户上。

源码对照 [已有铁路的检查](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/rail_cmd.cpp#L436) · [分配帧和回调](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L302) · [各队列配额](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L327) · [服务器开始分发](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network.cpp#L1267)

## 订单与车辆生命周期

修完线路只是提供了基础设施。玩家还要购买合适的车辆、组成车列并定义停靠策略。以下按普通往返货运列车概括主要状态，省略复杂条件订单、故障和折返等分支。

```mermaid
stateDiagram-v2
    state "车库待命" as Depot
    state "解析当前订单" as Order
    state "驶向目标" as Move
    state "等待通行" as Wait
    state "到站装卸" as Load
    state "离站及切换订单" as Leave
    [*] --> Depot
    Depot --> Order: 发车
    Order --> Move: 目标有效
    Move --> Wait: 通路暂不可用
    Wait --> Move: 可继续通行
    Move --> Load: 到达需停靠的车站
    Load --> Load: 满载条件尚未满足
    Load --> Leave: 允许发车
    Leave --> Order: 选择下一项
    Move --> Depot: 进入车库并停车
```

| 层次 | 例子 | 状态为什么要分开 |
| --- | --- | --- |
| 车辆规格 | 车型速度、牵引能力、允许货种 | 同一车型可以制造许多实例，内容扩展也能改规格 |
| 实际编组 | 车头拖着若干运煤车厢 | 改变编组会改变容量、重量和运行表现 |
| 长期订单 | A 站等满载，B 站卸货，再回 A | 多列车可共享同一份服务计划 |
| 当前动作 | 1 号车在 A 等货，2 号车在 B 离站 | 共享订单不要求两车同时到发 |
| 时刻表 | 计划行程时间、等待时间和实际偏差 | 有路线不代表班次稳定，晚点要按车记录 |
| 实际通行 | 当前走哪一段轨道，能否穿过前方道岔 | 由运行时的路网、方向、信号和其他列车共同决定 |

读代码时从 [CmdBuildVehicle](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle_cmd.cpp#L114)、[CmdInsertOrder](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/order_cmd.cpp#L622) 入手，再看 [ProcessOrders](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/order_cmd.cpp#L2095) 怎样依据当前状态选取订单并更新目的地。最后看 [Train::Tick](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L4202) 与[时刻表更新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/timetable_cmd.cpp#L467)。车辆类型各自实现移动细节，装卸、货包和经营统计有共享入口。

一个实用判断是，若两列共享订单的列车一起改去了错误的站，优先看订单表。若只有一列车在某个道岔前长期等待，优先看它的当前方向、目标、预约和信号。

## 寻路与铁路通行

从 A 到 B 可走两条线。北线更短，但有一列返程车正在通过道岔。南线较长，当前畅通。系统要解决三件事，目的地由订单给出，候选路径由寻路器评估，眼下能否进入某段轨道由运行规则裁决。

```mermaid
flowchart TD
    D[当前目标与行驶方向] --> R{已有适用预约}
    R -->|有| T[沿预约方向行驶]
    R -->|无| B{需要搜索分支}
    B -->|否| C[得到候选轨道]
    B -->|是| Y[YAPF 评估可达路径与代价]
    Y --> C
    C --> P{通行与必要预约满足}
    P -->|是| M[推进编组]
    P -->|否| W[等待或重新选路]
    W --> D
    T --> M
    M --> F[按车辆位置释放已通过区段]
```

### 搜索为什么要关心方向

车站可覆盖多格，同一个道岔从不同方向进入时，允许的出口也不同。寻路状态需要表达位置及轨道方向。YAPF 将搜索过程与交通方式的具体规则分离，铁路与公路分别定义可走的连接、目标判断和代价。对列车来说，最短几何距离不足以决定最合适的路径。

[ChooseTrainTrack](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L2778) 会优先看已有预约，对简单情况有快速分支，必要时才进入[路径搜索](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L2858)。因此“每辆车每一步都从起点搜索到终点”会高估正常成本。复杂枢纽、反复找不到路、频繁改线则值得单独测量。

### 信号与预约为什么分开

| 机制 | 主要问题 | 道岔案例 |
| --- | --- | --- |
| 区段信号 | 受保护区段能否允许列车进入 | 有车占用区段时，另一辆车可能需要在入口等待 |
| 路径信号与预约 | 能否取得一条到安全等待位置的无冲突路径 | 同一复杂路口内，互不冲突的两条路径有机会同时使用 |
| 寻路代价 | 在允许的选择中，哪个方向更合适 | 受线路条件和代价影响，最短线路可能不被选择 |
| 运行控制 | 本次移动是否继续、停车或重试 | 找到通往 B 的路线，仍可能停在当前信号前 |

如果玩家拆掉北线，已有地块、相关信号和寻路缓存都要感知变化。如果只是另一列车暂时占用了北线，就应首先检查运行时占用与预约。把两类情况都当作“B 不可达”，容易在正确的订单上反复修改。

源码对照 [YAPF 基础框架](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pathfinder/yapf/yapf_base.hpp) · [铁路路径选择](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pathfinder/yapf/yapf_rail.cpp#L597) · [路径预约](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L2952) · [轨道预约冲突](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/pbs.cpp#L80) · [信号区段更新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/signal.cpp#L655) · [列车控制](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L3372)

## 产业与车站

煤矿产了 100 单位煤，并不意味着 A 站会收到 100。生产、选择车站、车站库存和目的地接受度是相互关联的四个步骤。

```mermaid
flowchart TD
    I[煤矿产出] --> E[筛选附近可服务的车站]
    E --> Q[按公司和车站评分分配]
    Q --> A[甲公司 A 站]
    Q --> X[其他可用站点]
    A --> L[等待及装车]
    L --> B[到达 B 站]
    B --> D{符合交付条件}
    D -->|是| P[接收产业与运输收入]
    D -->|否| C[按订单与货流处理]
    L -->|服务间隔和积压改变| R[更新 A 站评分]
    R --> Q
```

### 附近有三座站时如何分

[产业外运](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/industry_cmd.cpp#L529)把待运产出交给车站分配逻辑。[候选筛选](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_cmd.cpp#L4631)考虑独占权、零评分和选择性服务等限制。单个候选站有直接路径。多个候选站时，[分配实现](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_cmd.cpp#L4688)先统计每家公司的最高评分，再在公司内部按各站评分分配。

假设甲有 A1、A2 两站，评分分别为 180、60，乙只有 X 站，评分为 120。只看进入多站分配阶段后各站的相对权重，忽略整数舍入和前面决定可分配总量的步骤。

| 车站 | 公司在可分配量中的份额 | 公司内部份额 | 最终相对权重 |
| --- | --- | --- | --- |
| 甲 A1 | 180 ÷ 300 | 180 ÷ 240 | 45% |
| 甲 A2 | 180 ÷ 300 | 60 ÷ 240 | 15% |
| 乙 X | 120 ÷ 300 | 120 ÷ 120 | 40% |

增加 A2 没有提高甲的最高评分，所以在这个例子里甲仍拿到 60% 的相对份额。实际可分配量还受最佳评分影响，余数也有专门处理。更值得改善的可能是班次和积压。

### 供货和收货分开检查

A 站有没有煤，先看煤矿的生产和候选站资格，再看按货种维护的服务评分。[站点评分](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_cmd.cpp#L3968)会参考等待时间、积货、车辆等信息，评分变化还有步幅限制。长期积压或低评分下，等待货物可能减少。一次装卸的数量核对和跨月库存核对要采用不同口径。

B 站能否交货，则要看[车站接受度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/station_cmd.cpp#L631)、周边产业和[实际交付](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1074)。车站名字叫“发电厂站”本身没有规则效力。站点扩建、产业关闭或内容规则变化后，过去成立的收货条件可能已经改变。

## 一车煤的完整路径

现在把镜头固定在一批煤上。假设 A 站恰有 100 单位来自同一来源、条件相同的煤，一列车有 60 单位空余容量，B 站能全部接收。本例关闭自动分配，省略其他车辆、货损和后续生产，表中数字表示一个装卸阶段全部完成后的状态。

```mermaid
sequenceDiagram
    participant I as 煤矿
    participant A as A站
    participant V as 运煤列车
    participant B as B站及接收方
    participant C as 公司
    I->>A: 产出经分配后形成等待货包
    V->>A: 进入装卸队列
    A->>V: 按容量取走60单位
    Note over A,V: A站余40，车内60
    V->>V: 行驶并累计在途信息
    V->>B: 按卸货规则尝试交付
    B-->>V: 接收60并核算运费
    V->>C: 本轮支付结算入账
```

| 时点 | A 站库存 | 车内 | B 站待转运 | 累计已交付 | 核对式 |
| --- | ---: | ---: | ---: | ---: | --- |
| 装货前 | 100 | 0 | 0 | 0 | 100 |
| 装货后 | 40 | 60 | 0 | 0 | 40 + 60 |
| 直接交付后 | 40 | 0 | 0 | 60 | 40 + 60 |
| 若改为强制中转，替代上一行 | 40 | 0 | 60 | 0 | 40 + 60 |

“已交付”和“等待下一辆车”是互斥口径。最终交给发电厂的 60 单位已经离开运输库存，再把它算作 B 站待运煤就会重复计数。

### 货包为什么比货物总数更有用

两批各 30 单位的煤可能来自不同矿区，一批刚装车，另一批已经换过两辆车。只记车内有 60，无法决定它们下一步该去哪里，也算不清之前的运输贡献。

| 货包信息 | 使用者 | 缺失后会出现什么问题 |
| --- | --- | --- |
| 来源、首站、首次装载坐标 | 交付和运价计算 | 无法核对来源或限制可计费距离 |
| 数量与在途期 | 容量、拆包、时间折价 | 换车可能把旧货误当成新货 |
| 运输位移信息 | 计费距离 | 车站内部搬运或绕路可能被错误计费 |
| 已分配的中转贡献 | 后续车辆结算 | 同一段运输可能重复记入车辆收益 |
| 下一跳等阶段信息 | 车站分组、车辆装载 | 去不同方向的货物可能装上错误班次 |

[拆包](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.cpp#L101)除了拆数量，还会把相应的中转分摊从原包扣除。合并时要先满足调用方的兼容条件，再累加数量和分摊。站内待发和车内运输阶段使用的信息不同，阅读字段时要同时看货包所处阶段。

### 到站后如何决定去留

[进入装卸](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle.cpp#L2231)和[车站集中装卸](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1916)负责不同阶段。前者建立车辆停站状态，后者按队列和装卸计时推进实际工作。[货物分类](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.cpp#L455)结合卸货标记、当前站是否接收、首站、后续停靠站和可用流向，区分留车、交付及转运。之后[卸车](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.cpp#L646)和[从车站装车](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.cpp#L855)按规则处理实际数量。

一列车到 C 换乘站却没有卸煤，先查该订单是否禁止卸货、是否指定转运，再查当前货流是否仍要求随车继续。最后才看列车的剩余容量和装卸计数。把“到站”直接实现成“清空所有车厢”，就无法支持直达、联运和部分卸货共存。

## 收入与中转结算

现在把 A 到 B 拆成 A 到 C、C 到 B 两段。第一辆车只把煤送到 C，第二辆车负责送到发电厂。玩家需要比较两辆车的贡献，同时公司只能拿到这批煤真正交付产生的运输收入。

```mermaid
flowchart TD
    A[车内货包] --> S{本次处理方式}
    S -->|继续乘车| K[保留在车内]
    S -->|中转| T[估算至本站的贡献]
    T --> F[更新货包的累计分摊]
    F --> H[留在中转站等下一班]
    H --> A
    S -->|最终交付| D[按实际接收量核价]
    D --> P[公司运输收入]
    D --> V[末段车辆的显示收益]
    F -.->|扣除此前分摊| V
```

### 公司现金和车辆贡献如何分开记账

假设第一段按当前条件估算的运输价值为 600，中转分摊比例设为 75%，此前没有其他分摊。最终交付收入假设为 1,200。单位是示例货币，不含运行费、贷款利息或建造成本。

| 阶段 | 计算 | 第一辆车显示贡献 | 第二辆车显示贡献 | 公司累计运输收入 |
| --- | --- | ---: | ---: | ---: |
| A 装车 | 尚未交付 | 0 | 0 | 0 |
| C 中转 | 600 × 75% | 450 | 0 | 0 |
| B 最终交付 | 1,200 − 已分摊的 450 | 450 | 750 | 1,200 |

[PayTransfer](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1223)先从截至当前的估算价值中减去历史分摊，再按配置比例计算本段贡献。[货包更新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.cpp#L531)保留这笔历史。[PayFinalDelivery](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1205)将交付利润放进 `route_profit`，车辆可见利润则减去历史分摊。最后在 [CargoPayment 收尾](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1171)分别更新公司金额与车辆年度表现。

一个反直觉的结果是，如果后半段延误非常严重，最终只值 400，而此前已分摊 450，末段车辆这笔显示贡献会是 −50。公司这次运输仍取得 400 的毛收入。要判断线路是否值得保留，还要扣除两段运行成本及相关开销。

### 运价受哪些因素影响

- **实际接收量**由[交付逻辑](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1081)确认。运到站、卸到站和最终被接收的数量有时不同。
- **计费距离**取运输位移向量的曼哈顿长度与首装位置到交付位置的曼哈顿距离中较小者。假设首末坐标为 (10, 20) 和 (40, 30)，后一个上限是 40 格。实际轨道绕行 70 格不会直接按 70 格付费。详见 [GetDistance](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/cargopacket.h#L210)。
- **货种、在途期与运价**共同决定基础收入。[运价函数](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L942)处理货物老化倍率、分段时间系数和可选内容回调。车辆的货物老化也有自己的计数逻辑，见[车辆周期](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle.cpp#L1023)。
- **补贴**在交付路径有独立判断，见[补贴处理](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1111)。因此用一个固定的“吨数乘距离乘单价”很难复算所有配置。

## 货运网络与自动分配

### 一张地图上的三种连接关系

| 层次 | 节点与连接 | 回答的问题 | 反例 |
| --- | --- | --- | --- |
| 物理路网 | 地块、方向、轨道连接 | 列车能否从 A 开到 C | 铁轨相邻却没有接对方向 |
| 运输服务 | 具体车辆、订单、停靠与装卸条件 | 有没有班次把煤从 A 运到 C | 铁路畅通，但只有客车经过且不停靠 |
| 货物流向 | 某货种的车站节点、服务边和流量份额 | A 站的煤应走 C 还是另一条中转线 | 两条路线都可达，但容量和需求不同 |

CargoDist 是自动货物分配机制。按[货种分配设置](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/settings_type.h#L667)，乘客、邮件、贵重类和其他货物可以采用不同策略。手动模式下，玩家可通过订单和明确的转运安排组织线路。自动模式下，系统根据站间服务估算需求并计算流向。对称模式考虑往返需求的关联，非对称模式允许两边需求独立变化。对称模式也不保证每班车的上下客人数相等。

### 为什么有直达车还需要换乘

假设已有 A 到 B 的直达班次，另外还有 A 到 C、C 到 B 两段服务。直达线频次低，换乘线运力大。允许自动分配时，系统可针对不同来源在站点维护经不同下一跳的份额。它不必事先给每个单位货物保存一条永久不变的完整轨迹。

```mermaid
flowchart TD
    O[车辆订单与服务记录] --> G[按货种形成站间图]
    G --> D[估算站间需求]
    D --> M[结合容量分配流量]
    M --> F[形成各站下一跳份额]
    F --> A[A站待发货物]
    A -->|直达班次| B[B站]
    A -->|换乘班次| C[C站]
    C --> B
    B -->|服务数据更新| G
```

[服务边](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraph.h#L40)保存容量、使用量、旅行时间累计及最近更新等信息。[订单与链路刷新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/refresh.cpp#L38)处理服务关系，[图更新](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraph.cpp#L189)维护对应边。图上出现一条边表达的是某种运输服务，其方向和货种都有意义。

### 后台任务如何计算

[调度器构造函数](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp#L144)注册了六个有顺序的处理器。理解这个顺序比记住算法缩写更有用。

| 顺序 | 处理器 | 输入和输出 |
| --- | --- | --- |
| 1 | `InitHandler` | 把任务中的图整理成供计算使用的节点和边 |
| 2 | [DemandHandler](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/demands.cpp#L290) | 根据供给、可接受性与分配模式建立需求 |
| 3 | [MCF 第一轮](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/mcf.cpp#L369) | 在多组起终点共享运力时，为需求寻找路径并分配流量 |
| 4 | [FlowMapper](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/flowmapper.cpp#L19) | 把路径上的流量映射到按来源和下一跳组织的份额 |
| 5 | [MCF 第二轮](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/mcf.cpp#L556) | 在已有分配基础上继续处理剩余需求 |
| 6 | 最终映射 | 再次整理流向，供后续合并到车站货物数据 |

如果玩家刚开通 C 到 B 的摆渡线，A 站的旧积货未必立刻改道。先确认这条服务能装目标货物、允许相应的停靠和装卸，再核对站间图是否已刷新、是否已经重算并合并结果。列车寻路再快也无法替尚不存在的运输服务分配货物。

## 后台计算与线程边界

机器性能不同，后台任务可能分别在第 200 和第 240 步算完。若两端都在算完的瞬间替换车站流向，那么第 210 步到站的同一列车就可能装上不同的货物。OpenTTD 把计算完成和结果生效分开。

```mermaid
sequenceDiagram
    participant W as 世界循环
    participant S as 货流调度器
    participant J as 后台任务
    participant T as 当前车站
    W->>S: 到达任务启动时点
    S->>J: 复制服务图与设置
    W->>T: 继续使用已经生效的流向
    J-->>S: 完成计算并标记就绪
    W->>S: 到达计划合并时点
    S->>J: 等待任务结束
    S->>T: 核对图、节点和边
    alt 仍然有效
        T->>T: 合并新流向
    else 已拆站或关系变化
        T->>T: 清理过期流向
    end
```

- **固定输入。** [任务对象](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphjob.h#L171)复制图和设置，保存计划合并日期。[处理器契约](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.h#L27)限制计算访问任务以外的状态。
- **安排生效时间。** [OnTick_LinkGraph](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp#L202)按经济日期、日内进度和重算间隔安排启动及合并。[JoinNext](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp#L68)检查任务是否到期。
- **处理慢任务。** 单机或服务器在需要时可通过[暂停控制](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp#L169)等候计算。客户端在实际合并时也可能等待自己的任务。创建线程失败时存在[同步计算路径](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphjob.cpp#L65)。
- **重新验证输出。** [合并阶段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphjob.cpp#L90)先等待线程，再处理任务运行期间被删除或改变的站点与服务边。仅靠任务启动时的快照无法证明当前仍可写入。

上游[货流计算说明](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/linkgraph.md#L19)还讨论了计算时间与精度的取舍。给后台任务更长的运行时间能降低到期仍未完成的风险，代价是新运力需要更久才会反映到流向中。

这个设计适合耗时、可以拿到独立输入、允许延后生效的工作。眼前道岔是否能进入需要立即依据当前预约判断，不能照搬这种延迟合并方式。

## 多人命令同步

联机设计可以归结为三个约定。各端从能继续运行的同一世界起步，按同样的顺序执行改变世界的外部操作，再对相同的输入运行确定性规则。服务器掌握准入、命令分发和时序控制，客户端拥有足以本地推进模拟的世界状态。

### 命令经过哪些队列

```mermaid
flowchart TD
    U[客户端提交] --> A[服务器按连接接收]
    H[主机或服务器脚本提交] --> L[本地等待队列]
    A --> P[按额度与暂停规则分发]
    L --> P
    P --> F[写入目标帧]
    F --> X[服务器本地执行队列]
    F --> Y[各连接的发送队列]
    Y --> Z[客户端待执行队列]
    X --> S[服务器按帧执行]
    Z --> C[客户端按帧执行]
    S --> R[推进各自世界并在指定帧校验]
    C --> R
```

服务器会先处理自己的等待队列，再遍历连接的输入队列。具体分发受配额和暂停许可约束。分发时给各端安排相同的游戏动作，发起者标记和回调可按接收者区别处理。因此所有人都看到同一段轨道，只有发起者需要收到某些操作反馈。

[本地取队列](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L257)时，目标帧在未来就先停下，等于当前帧才解包执行，目标帧落在过去则属于严重时序错误。已经走过的帧不会被随意补上一条迟到操作，否则后续所有派生状态都要重新推算。

### 三个帧号如何配合

| 变量 | 含义 | 作用 |
| --- | --- | --- |
| `_frame_counter` | 本机已经推进到的网络帧 | 选取现在必须执行的命令 |
| `_frame_counter_server` | 客户端知道的服务器进度 | 判断需要追赶多少 |
| `_frame_counter_max` | 服务器已许可的推进上限 | 限制客户端自行向未来运行的范围 |

假设客户端刚得知服务器位于第 100 帧，允许推进到 104 帧。本机只有 97 帧，就先补算到 100。之后在许可窗口内继续推进。若到了 104 仍没收到新许可，就不能自行进入 105。服务器按[当前上限加一](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L305)给本轮新分发的命令安排目标帧，避免把新命令放到某些客户端已获准走完的过去。

同一帧的顺序同样重要。[服务器循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network.cpp#L1279)和[客户端循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L225)都先增加帧号，再执行到期命令，然后调用 `StateGameLoop`。这一顺序决定了本帧列车看到的是刚修好的轨道，还是施工之前的地形。

### 线路上会传输什么

| 消息职责 | 携带的信息 | 收到后做什么 |
| --- | --- | --- |
| 建立世界 | 起始帧、存档数据和传输完成信息 | [客户端加载存档](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L847) |
| 发起命令 | 公司、命令标识、参数及相关元信息 | [服务器校验并排队](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L1107) |
| 分发命令 | 命令内容、目标帧、发起者标记 | [客户端入队](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L961) |
| 帧许可 | 服务器当前帧和推进上限等 | [更新进度与应答](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L911) |
| 同步检查 | 检查帧与模拟随机状态 | [记录待核对样本](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L946) |
| 进度应答 | 客户端帧等信息 | [服务器评估追赶情况](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L1248) |

核心游戏连接走 [TCP 游戏协议](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/core/tcp_game.h)。可靠有序传输解决字节到达顺序，业务层还需要决定操作在哪一帧生效。服务器发现、连接协调和管理分别有 [UDP 处理](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_udp.cpp)、[协调服务](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_coordinator.cpp)和[管理接口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_admin.cpp)，它们的职责与列车运动同步不同。

### 与快照型同步对照

| 问题 | OpenTTD 的命令同步 | [DDNet 的快照与预测](DDNet.md#共享角色模拟) |
| --- | --- | --- |
| 持续传输的重点 | 排定执行帧的外部操作和推进许可 | 玩家输入及服务器生成的可见状态快照等 |
| 玩家暂时没有操作 | 各端仍继续推演运输与经济 | 客户端持续消费服务器状态并做本地表现 |
| 客户端偏离 | 检测到失步后连接报错，需要重新建立一致起点 | 可依据新的权威状态调整预测并重演输入 |
| 主要工程压力 | 世界可复现、存档完整、各端算得动 | 快照大小、输入延迟、插值与校正体验 |

OpenTTD 的取舍在经营模拟中很有吸引力。数百辆列车可以依订单自行运行，玩家偶尔修改线路。若每个对象每一步都要接收不可预测的外部输入，或者客户端不能获得完整世界，采用同样方案之前就要重新估算代价。

## 中途加入与断线恢复

联机加入的难点是传输期间服务器可能仍在运行。快照取在第 500 帧，玩家加载完成时服务器可能已到 580 帧。只交给新玩家一份 500 帧的存档，会漏掉之后的施工和调度变更。

```mermaid
sequenceDiagram
    participant J as 新客户端
    participant S as 服务器
    participant Q as 命令队列
    participant W as 世界与存档
    J->>S: 请求加入并完成兼容性及准入检查
    S->>J: 通知起始帧
    S->>Q: 复制已排定但尚未执行的命令
    S->>W: 生成该时点的存档数据
    W-->>S: 可传输的存档
    S->>J: 传送数据并结束地图传输
    Note over S,Q: 期间新分发的命令也要保留
    J->>J: 读档并修复引用
    J->>S: 确认加载完成
    S->>J: 发送排队命令、帧许可和检查信息
    J->>J: 按帧追赶
    J->>S: 报告进度
    S->>S: 检查是否可进入正常联机状态
```

### 容易漏掉的两批命令

- **取存档之前已经排定，但尚未发生。** 假设第 499 帧就排好了第 505 帧的铺轨。第 500 帧的地块仍然为空。[NetworkSyncCommandQueue](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L246)把本地待执行命令复制给加入者。如果仅从开始下载之后记录新命令，就会漏掉这次铺轨。
- **存档生成后新排定。** 另一人在下载期间调整了订单。[分发逻辑](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L307)把处于地图传输及后续适用阶段的连接纳入发送目标，保证新客户端能接上后面的变化。

服务器的 [SendMap](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L578)把起始帧、队列衔接和 `SaveWithFilter` 放在同一过程。这里的 Map 包含可恢复的游戏世界，远超一张地形图。客户端[加载成功](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L866)后，服务器进入 [PreActive](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L1064)，再根据[进度应答](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L1260)判断是否进入 Active。实现允许一定帧差，因此完成下载、读档成功、成为活跃连接是三个不同事件。

### 掉线后留下什么

普通玩家掉线结束的是连接。公司、车辆、货物和订单属于服务器正在运行的局。只要公司仍存在且游戏继续推进，列车可以继续经营。空公司清理、暂停、加入权限和服务器重启等设置会影响实际结果。

重新加入要以服务器提供的世界和当前准入条件为准。是否能继续经营原公司，与能否把世界加载成功是两个独立问题。服务器进程若崩溃，恢复范围取决于可用存档及额外运维措施。加入时的临时命令队列不等同于持久化的逐命令日志。

## 确定性与失步诊断

把“同一输入得到同一输出”落实为四个可检查的条件。

| 条件 | 破坏条件的例子 | 可能出现的第一个差异 |
| --- | --- | --- |
| 起点完整 | 漏存车厢在途期或地块轮转位置 | 读档后第一次计价或产货时间发生变化 |
| 命令顺序和语义相同 | 一个端先拆轨、另一个端先放车 | 对同一格可否施工判断不同 |
| 模拟读取相同的输入 | 窗口打开一次就消耗一次模拟随机数 | 下次产业更新或随机事件走了不同分支 |
| 派生数据行为一致 | 一端未使寻路缓存失效，或过早应用后台结果 | 列车选了另一条路或装了另一批货 |

### 为什么报错时刻可能晚于出错时刻

```mermaid
flowchart TD
    A[同一处道岔] --> B[客户端甲选择北线]
    A --> C[服务器选择南线]
    B --> D[甲先到站并装货]
    C --> E[服务器上的另一列车先装货]
    D --> X[库存与服务统计出现差异]
    E --> X
    X --> Y[后续随机调用可能发生变化]
    Y --> Z[到检查帧时发现失步]
```

[服务器](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network.cpp#L1291)采集模拟随机状态，[客户端](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_client.cpp#L232)到指定帧进行比较。该版本通常比较一个状态字，编译选项可增加另一个。发生不匹配时报告失步并结束相应连接。这个检查成本低，但没有逐项比较每块地、每台车和每笔钱。两个不同世界仍可能暂时拥有相同随机状态。

[随机数接口](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/core/random_func.hpp#L101)把交互用随机序列与模拟用序列分开。只在本地发生的事情，例如打开窗口时选择装饰效果，不应改变影响各端世界的随机调用次序。反过来，决定产业产量的逻辑也不能依赖本地交互随机序列。

### 怎样定位第一处分歧

1. 保留故障前可复现的存档、程序版本、内容包及设置，记下检查报错帧和近期操作。别只收集报错时的画面。
2. 先用同一存档短距离运行，比较公司资金、车头位置、订单进度、站内库存及随机状态。加载后立刻不同，优先查字段恢复和缓存重建。
3. 若某次操作后才分开，按帧、命令顺序、公司和参数缩小范围。尤其检查仅估价时是否改了正式对象，以及本地回调是否绕过命令修改世界。
4. 若只在特定路网或高负载下出现，进一步对照选路、货流任务启动与合并时点、缓存失效。用“首次出现不同的地块或车辆”定位逻辑，避免把最终报错帧当成根因。

上游[失步说明](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/desync.md#L71)和[常见原因](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/desync.md#L114)给出了具体检查方向。[缓存调试](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/desync.md#L140)说明如何用 `-d desync=2` 启动逐步校验。此类诊断会增加负载，做性能测量时应单独记录是否开启。

## 存档与世界恢复

假设存档时 1 号车刚在 C 卸下 60 单位煤，2 号车还没来，货流重算任务正在后台运行。可用的存档必须让下一班车按正确的流向装走这批煤，并在 B 交付时扣除已有分摊。仅恢复车的坐标和公司的余额远远不够。

### 保存的是哪些东西

OpenTTD 用[带标识的区块](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/savegame_format.md#L60)组织不同领域的数据。一个领域可能跨越多个区块，历史格式还保留旧处理路径。以下是阅读入口，不能把这张表当作完整二进制规范。

| 对象 | 区块或实现 | 为这次中转保留的关键内容 |
| --- | --- | --- |
| 地图 | [MAPS、MAPT 等](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/map_sl.cpp#L357) | 尺寸、地块及分类字段 |
| 企业与产业 | [PLYR](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/company_sl.cpp#L596) · [INDY](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/industry_sl.cpp#L214) | 经营状态、产业数据及归属关系 |
| 车站 | [STNN 等](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/station_sl.cpp#L799) | 站点、货物和相关对象的引用 |
| 车辆 | [VEHS](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/vehicle_sl.cpp#L1115) | 编组、位置、当前动作、货物和订单关联 |
| 订单 | [ORDL 及历史处理器](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/order_sl.cpp#L332) | 车辆共享的计划和旧格式转换所需信息 |
| 货包 | [CAPA](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/cargopacket_sl.cpp#L145) | 数量、来源、运输历史和分摊 |
| 货流 | [LGRP、LGRJ、LGRS](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/linkgraph_sl.cpp#L344) | 图、在途计算任务、排程关系 |
| 全局演进 | [日期与随机状态](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/misc_sl.cpp#L95) | 日期细分、地块轮转位置、随机状态和部分周期计数 |
| 脚本 | [AI 保存逻辑](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/ai_sl.cpp#L44) · [整局脚本保存逻辑](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/game_sl.cpp#L35) | 脚本选择、版本及脚本提供的保存数据 |

### 从内存区块到可运行的世界

```mermaid
flowchart TD
    A[确定保存时点] --> B[各模块写入内存区块]
    B --> C{输出目标}
    C --> D[本地文件]
    C --> E[新客户端的数据流]
    D --> F[按版本读取各区块]
    E --> F
    F --> G[建立对象与原索引]
    G --> H[统一修复跨对象引用]
    H --> I[迁移历史数据与重建缓存]
    I --> J[恢复货流调度和脚本]
    J --> K[继续演算]
```

[DoSave](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/saveload.cpp#L3103)先把区块写入内存，再尝试启动保存线程处理后续输出，必要时走同步路径。这解释了为什么即便启用了后台保存，大世界在截取和序列化阶段仍可能有停顿。网络加入复用 [SaveWithFilter](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/saveload.cpp#L3135) 接口，输出目的地不同。

正常读档的[关键顺序](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/saveload.cpp#L3266)如下。

1. **读取区块。** `SlLoadChunks` 还原不同领域的数据。以[车站为例](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/station_sl.cpp#L820)，加载器根据索引创建车站或路点。此时后面的区块可能还没有读到。
2. **修复引用。** `SlFixPointers` 让需要引用其他对象的字段指回当前进程中的实例。若先读车辆再读订单，第一阶段不能假定目标对象已存在。
3. **迁移和重建。** [AfterLoadGame](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/afterload.cpp#L557)处理历史版本差异和依赖关系。[车辆第一阶段恢复](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/vehicle_sl.cpp#L261)根据后继恢复前驱，还要处理旧版共享订单关系。不能只靠字段长度一致就判定存档兼容。
4. **让世界重新运行。** [恢复后段](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/afterload.cpp#L3435)初始化相关缓存，恢复货流任务并在合适的时机启动脚本。[AfterLoadLinkGraphs](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/saveload/linkgraph_sl.cpp#L233)重新启动所需任务。存进去的是任务数据和排程，无须保存操作系统线程的执行栈。

### 如何判断一个字段应不应该存

| 提问 | 示例 | 建议 |
| --- | --- | --- |
| 由其他数据能否唯一推导 | 编组的后继已知，可反建前驱 | 明确重建顺序，避免两份关系冲突 |
| 两个看似相同的世界，缺少它会不会走向不同结果 | 随机状态、在途期、当前订单进度 | 保存或给出严格等价的恢复办法 |
| 它是否影响任务未来何时生效 | 货流任务的输入图、设置与计划合并日期 | 保留能重做任务的输入和排程 |
| 它是否仅为本机表现服务 | 窗口展开状态、镜头偏好 | 即使为便利而保存，也不应改变运输结果 |

这是从上游实现提炼的设计判断。能加载、能显示、能继续产生相同结果，是三种强度不同的验证。

## 脚本与内容扩展

OpenTTD 有三类容易混在一起的扩展。选择时先问扩展在替谁做决策，还是在改变全体参与者都要使用的规则数据。

| 扩展 | 适合表达 | 联机时的执行位置 | 与世界的交互 |
| --- | --- | --- | --- |
| 公司 AI | 自动寻找运输机会、购车、建路、调度车队 | 允许多人 AI 时由服务器运行公司实例 | 在公司上下文查询与发起命令 |
| Game Script | 整局目标、城市挑战、任务和奖励 | 服务器运行整局脚本实例 | 以全局规则身份调用允许的 API，必要时切换上下文 |
| NewGRF | 车型、货种、产业、图像以及受支持的规则回调 | 影响模拟的内容必须在参与演算的端保持兼容 | 由加载器和领域代码在查询规格、生产、计价等环节使用 |

```mermaid
flowchart TD
    A[公司 AI] --> S[脚本运行时及 API]
    G[整局脚本] --> S
    S -->|查询| W[当前世界]
    S -->|请求改动| C[命令框架]
    U[玩家界面] --> C
    C --> N[联机排序与各端执行]
    N --> W
    X[NewGRF 内容] --> R[车辆和产业规格及回调]
    R --> W
    R --> C
```

### 跟踪一次脚本建路

[ScriptRoad](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/script/api/script_road.cpp#L510)先检查调用模式、起终点合法性、轴向和道路类型，再发起 `BuildRoadLong`。[脚本命令适配层](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/script/api/script_object.hpp#L414)处理估价、异步模式、网络回调与结果。脚本可在等待期间挂起，后续由[脚本实例](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/script/script_instance.cpp#L186)继续调度。

联机时，客户端不必重复运行竞争对手的 AI，再猜它会不会选同一条路。[AI 主循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/ai/ai_core.cpp#L82)和[整局脚本主循环](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/game/game_core.cpp#L31)都对网络角色做了明确分支。客户端通过命令得知会改变世界的动作。与此同时，动作执行时用到的车辆和产业规则仍须一致，因此加入流程有[版本检查](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L897)和 [NewGRF 检查](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L410)。

### 如何选择扩展点

- 增加一种有特殊载重和费用的车，先查 [NewGRF 车辆规格](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/newgrf_engine.cpp)及现有回调是否足够。
- 让竞争对手自动给积压车站加车，考虑[公司 AI](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/ai/ai_instance.cpp)，用查询选择目标，用命令完成投资。
- 设定全体公司协作完成的运输目标，考虑[整局脚本](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/game/game_instance.cpp)及可用的统计接口。
- 若要改变底层轨道预约语义，先检查核心铁路与寻路代码，同时评估命令、存档和多人确定性的影响。仅在界面上增加按钮不能让各端获得新的运行规则。

## 专用服务器与运行维护

带界面的主机兼有玩家界面和服务器职责。专用服务器用 [VideoDriver_Dedicated](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/video/dedicated_v.cpp#L196)驱动主循环，处理启动模式、控制台输入、运行步和等待。两种模式共用游戏规则。停掉图形绘制后，交通模拟、货流计算、命令和存档的成本仍在。

### 最小运行方式

下列命令是两种独立的启动示例。假定已安装可运行的 OpenTTD，具备所需资源，第二条示例中的存档也已存在。

```sh
openttd -D
openttd -D -g /srv/openttd/saves/coal-network.sav
```

`-D` 选择专用服务器，`-g` 指定启动时打开的游戏。实际运行前先确认计划使用的配置、资源、存档路径和服务器可见性。配置和资源可能来自不同搜索路径，详见[运行目录说明](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/directory_structure.md)。启动选项见[程序参数](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/openttd.cpp#L163)及[上游联机手册](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/multiplayer.md)。

| 运行环节 | 应检查的内容 | 原因 |
| --- | --- | --- |
| 建局前 | 程序版本、地图尺寸、经济时间、货流模式、脚本与内容包 | 共同决定模拟条件和客户端加入要求 |
| 开放加入前 | 用另一实例加入，检查地图传输、读档和追帧 | 服务器能启动只能证明本机初始化成功 |
| 长期运行 | 模拟步耗时、连接落后、加入等待、存档时长、内存与磁盘 | 能区分持续负载、周期尖峰和网络瓶颈 |
| 保存与重启 | 保留多代存档，记录依赖内容，定期用副本试恢复 | 避免只保留一个未经验证的最新文件 |
| 版本更新 | 在独立副本中读旧档、推进一段时间并重新加入 | 兼容性问题可能要到下次装卸或重算才暴露 |

这些是运维建议。上游实现提供服务器、设置、控制台、自动存档和管理协议等能力，备份保留周期与恢复目标需要由运营者制定。

## 性能瓶颈与扩展边界

### 应按什么规模测量

| 改变一个变量 | 重点观察 | 对应实现 |
| --- | --- | --- |
| 地图面积增加一倍 | 地块轮转工作量、内存占用、保存体积 | [RunTileLoop](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/landscape.cpp#L805) |
| 同一线路增加车辆 | 车辆遍历、编组更新、信号等待和装卸排队 | [CallVehicleTicks](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/vehicle.cpp#L988) |
| 车辆数不变，增加复杂道岔与改线 | 寻路调用量、候选路径、预约重试 | [列车选轨](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/train_cmd.cpp#L2778) |
| 货运站互联程度提高 | 每个货种的图规模、需求对、任务耗时与合并等待 | [货流调度](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphschedule.cpp#L202) |
| 玩家人数上升，经营规模不变 | 命令扇出、连接队列、传输量和追帧差 | [命令分发](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_command.cpp#L302) |
| 多人先后加入同一张大地图 | 生成存档、传输、读档、追赶四段时间 | [地图发送排队](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/network/network_server.cpp#L545) |

带界面时可打开帧率窗口，专用服务器可用控制台的 [`fps` 命令](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/console_cmds.cpp#L3120)。先看[性能指标分组](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/logging_and_performance_metrics.md#L58)，区分游戏循环、车辆和世界更新。上游说明中演示的帧率数字与当前代码常量有差异，本篇用[当前代码的计算方式](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/framerate_gui.cpp#L209)。

测量时固定版本、地图种子或基准存档、内容和订单，分别记录普通运行、自动保存、玩家加入、货流合并四个时间段。建议报告每步中位数、P95、P99、最慢步和对应事件。只看界面帧率，无法区分绘制延迟与世界推进变慢。

例如普通运行稳定，一有人加入所有人都停顿，先测生成内存区块阶段。若只有新玩家很久进不来，再把下载、读档、追赶分别计时。若追赶期间每秒只能补算与服务器新增量相同的帧数，差距就不会缩小，优化下载带宽只能解决前半段。

### 哪些设计很难直接放大

每个参与端运行整个世界，对 CPU、内存、内容一致性和世界信息可见范围都有要求。把世界沿行政边界分给不同进程，会立刻碰到跨界列车、跨区信号预约、共享公司资金和跨区货物流向。若确实需要分区，首先要规定交界对象的写入者、跨区事件的顺序和共同存档时点，再讨论并行化能带来多少收益。

最容易独立出来的工作通常具有明确输入、有限输出和可安排的合并时间。货流任务提供了一个实际样本。把会直接竞争同一段轨道的列车各自放到任意线程运行，则需要额外解决顺序与互斥问题。

## 验证与故障实验

下表列出建议的学习实验和预期结果，供调试时逐项核对。上游现有测试可从[构建清单](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tests/CMakeLists.txt)、[地块区域测试](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tests/tilearea.cpp)和[地形高度测试](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/tests/landscape_partial_pixel_z.cpp)入手。

| 实验 | 控制条件和操作 | 观察点与预期 |
| --- | --- | --- |
| 只估价不建造 | 固定同一模拟帧，重复估同一格并取消 | 地块、资金、正式持久状态与模拟随机序列不因试算改变 |
| 抢占同一地块 | 两家公司在同一空格提交同向铺轨，记录实际执行顺序 | 只有符合条件的第一次建造扣费，各端归属一致 |
| 检查共享订单 | 两车共享 A、B 订单，一车在途时修改共同目的地 | 共同计划按规则改变，车辆位置和各自装卸进度仍独立 |
| 核对货量 | 固定 100 单位库存、60 容量，排除生产和损失 | 装后站内 40、车内 60，交付和中转不能重复计量 |
| 核对转运收入 | 记录 C 站分摊、B 站收入，排除其他收支 | 中转不增加对应的公司现金，最终交付按实际收入记账 |
| 检查后台合并 | 货流计算启动后拆除一座中转站 | 旧结果不得把已删除节点重新加入有效流向 |
| 读档继续 | 在中转等待时保存，从同一存档按同一帧序列重放 | 比较装载去向、货包分摊、到站时刻和公司收入 |
| 中途加入 | 保存时已有未来命令，传输期间再提交一条 | 新玩家追赶后两次改动都出现，每条恰好生效一次 |
| 只改变本地显示 | 两端分别移动视口、切换不同窗口 | 同一模拟帧的车辆、资金和随机序列保持一致 |
| 区分卡顿与失步 | 保留相同命令流，比较落后帧数和指定帧状态 | 落后但追上后结果相同属于进度差，同帧出现不同结果才是状态分歧 |

实际比较时应按对象 ID 排序，取影响玩法的字段做摘要，同时保留首个差异对象的详细值。直接比较两个存档文件的原始字节会把视口、压缩方式等差别混进来。这个按领域比较的方法是额外的测试建议，与上游网络随机状态检查分开使用。

## 从零理解这套设计

如果学习目标是掌握设计思路，可以按下表逐层增加约束。每一层都能回答一个可观察的问题，上一层的结果也能为下一层提供验证依据。

| 顺序 | 最小范围 | 完成这一层应能解释什么 |
| --- | --- | --- |
| 1 | 一张小地图、两家公司、一条单格铺轨命令 | 谁拥有地块，什么时候付钱，试算为什么没有副作用 |
| 2 | 两站、一辆车、一组循环订单 | 无人操作时世界怎样继续，为什么同一目标仍需要运行时选路 |
| 3 | 增加第二辆车和一个道岔 | 可达与可通行有何区别，谁取得冲突路径 |
| 4 | 加入供货方、接收方、车站队列和货包 | 每个阶段货在哪里，哪些变化由订单触发，哪些由周期触发 |
| 5 | 增加中转站和另一辆车 | 怎样分摊贡献，同时避免重复给公司付款 |
| 6 | 保存并在中途恢复 | 哪些信息无法从地图外观恢复，哪些缓存可以重新构造 |
| 7 | 让两份世界按相同帧序列执行命令 | 如何定位第一次不同，怎样让新加入者接上未执行命令 |
| 8 | 增加自动分配、后台任务与脚本 | 怎样允许计算和决策异步发生，同时保持统一的生效顺序 |

最值得回到源码反复阅读的三个交界处，是[命令从试算转入执行](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/command_func.h#L424)、[货包从中转转入真实结算](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/economy.cpp#L1205)、[后台结果从完成转入生效](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/src/linkgraph/linkgraphjob.cpp#L90)。三处都要求把“现在知道了什么”和“现在可以修改什么”分清楚。

## 参考与版本

- [固定版本源码树](https://github.com/OpenTTD/OpenTTD/tree/2630900f338edbdf0c17ea8f762d7c4d76f021d5)用于核对文件位置、调用顺序和具体常量。后续版本可能调整字段和入口。
- [上游 README](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/README.md)、[多人运行手册](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/multiplayer.md)与[联机架构及失步说明](https://github.com/OpenTTD/OpenTTD/blob/2630900f338edbdf0c17ea8f762d7c4d76f021d5/docs/desync.md#L20)提供背景。旧说明中的部分命令函数名与该提交的模板接口不同，代码追踪以文中固定链接为准。
- [OpenTTD 手册的货物条目](https://wiki.openttd.org/en/Manual/Cargo)可辅助对照游戏界面中的货物概念。本文的数值示例用于拆解机制，具体一局以货种、设置、内容包与运行状态为准。
- [返回学习索引](README.md) · [专用服务器通用设计](Dedicated-Server.md) · [DDNet 多人协作竞速游戏详细设计](DDNet.md)

