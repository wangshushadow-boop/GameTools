# 自由搭建与破坏 · Agent 技术大纲

> 临时工作稿 · 2026-12-18 · 适用仓库为 GameTools 和平级的 GalaxyHaven。14 项任务中，GameTools 的 7 项均已验证，GalaxyHaven 的 G1 至 G7 待做。进度和验证范围见第 8 节，接手时以当前代码、测试和各仓库的开发约定为准。

**目标体验**　两名玩家在同一颗星球上搭起一间房。甲在墙上切出能通行的门洞，乙加柱加固，再从外面拆梁、挖空地基。没有失稳的部分继续承重，脱离的部分成片下落，可以撞坏另一面墙、被绞盘拖走。清理现场后，玩家可以在原处重新搭建。

参考 [Aftershock 试玩研究](docs/aftershock.md) 中的局部开口、成片脱离与残件交互。下面的算法是本项目的设计选择，原作内部实现未知。

## 1. 从哪里开始

**按计划下一项是 GalaxyHaven 的 G1 联机建造。** GameTools 已通过[双支点桥面](examples/build_bridge.cpp)与[跨块切墙](examples/cut_wall.cpp)两项纯 C++ 联合验证。G1 从 B1 放置和 D1 支撑开始。切墙的引擎接入安排在 G4，需先完成 G1 至 G3 的联机搭拆和状态恢复。

| 里程碑 | 玩家或测试者可以验证什么 | 所需任务 |
| --- | --- | --- |
| M1 规则可测 · 已验证 | 搭双支点桥面，断一处仍连通，修回后再拆，最后整片脱落 | D1、B1、T1 |
| M2 联机搭拆 | 两人抢同一位置只有一人成功。拆柱、挖地基会让屋顶掉落，两端能在清场后重建 | G1、G2、G3 |
| M3 局部改形 · 规则已验证 | 搭墙、开门洞、补洞、切断最后一条连接。能穿过洞口，残墙正确分组 | V1、V2、V3、T2 已验证，G4、G5 待做 |
| M4 破坏后的互动 | 爆破、坠落撞击、绞盘共用已有结构和残件，不重复结算 | G6、G7 |

在 GameTools 复核时，先读 `AGENTS.md`、根 README 和目标模块 README。按第 7 节验证全量构建与安装，或按[跨块切墙联合验证](examples/README.md#跨块切墙联合验证)只构建体素与结构破坏模块。

进入 M2 时，可在游戏工程开新会话使用下面的指令。

```text
在 GalaxyHaven 执行 ../GameTools/PLAN-build-destroy.md 的 G1。先读本仓库 AGENTS.md、
README 和第 2 节列出的代码，检查所用 GameTools 版本是否具备 T1 的能力。
仅实现 G1，复用原型规则，按第 6、7 节做一服双端验证。返回三端证据、未验证项与下一步。
```

## 2. 代码边界和现有基础

| 位置 | 已有基础 | 这次扩展的职责 |
| --- | --- | --- |
| [GameTools](README.md) | [Math](modules/math/README.md)、[Inventory](modules/inventory/README.md)、[Building 的 B1](modules/building/README.md)、[Destruction 的 D1](modules/destruction/README.md) 与 [Voxel 的 V1、V2、V3](modules/voxel/README.md) 已实现 | 接收普通数据，返回放置计划、编辑差量、单元归属或失去支撑的分组。每个模块可独立构建和测试 |
| GalaxyHavenGameplay | 球面地形编辑、岩层断裂、地面碰撞，以及本地建造原型的吸附、静载与失效判定 | 转换坐标、构造计算输入、组合规则，提供无渲染环境也能运行的碰撞和共享逻辑 |
| GalaxyHavenServer | 专用服务端负责权威裁决 | 验证意图、检查版本、提交世界变化、裁定影响玩法的物理结果和同步范围 |
| GalaxyHavenClient | 输入、镜头、预览、表现 | 发送意图，显示拒绝原因，应用已确认结果，播放粉尘、声音和纯表现碎屑 |

**接手游戏任务时先定位这些代码。** 在 `../GalaxyHaven` 读 `AGENTS.md`、`README.md` 和目标代码。下表路径相对该仓库的 `Source/`。联机地形可用，自由建造仍是本地原型。后续只验收专用服务端与客户端联机。

| 入口 | 复用重点 |
| --- | --- |
| `GalaxyHavenGameplay/Public/Building/GHHomeBuilding.h`、`GalaxyHavenGameplay/Private/Building/GHHomeBuilding.cpp` | 构件状态、局部基准、旋转、地表采样、放置与拒绝原因。拆出可复用计算，射线和重叠查询留在游戏 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingSupport.cpp`、`GalaxyHavenGameplay/Private/Tests/BuildingSupportTest.cpp` | 对角柱、单柱弯矩、地基接触区、过载、连续失效。保留既有判定，避免仅凭连通性判稳 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingPhysics.cpp`、`GalaxyHavenClient/Private/Building/GHBuildingView.cpp` | 脱落、向球心施力、撞击、预览与模型。检查无界面服务端能独立创建碰撞，不能依赖客户端视图 |
| `GalaxyHavenGameplay/Private/Planet/GHTerrainSync.cpp`、`GalaxyHavenGameplay/Private/Planet/GHFallenRock.cpp` | 借鉴增量、确认、晚加入和刚体复制。保留现有地形密度场与网格生成 |

三个新模块之间不互相持有世界状态。由游戏或测试示例传递数据。只在确有复用需求时增加依赖，不建立全局世界管理器。材料表、工具参数、权限、网络、持久化和 UE 类型均留在调用方。

## 3. 一次操作的完整流程

```mermaid
flowchart TD
    A[客户端预览并发送操作意图] --> B[服务端去重并复核命中、权限和版本]
    B --> C{操作类型}
    C -->|搭建或替换| D[Building 计算吸附与占位]
    C -->|拆件或断接头| E[移除指定构件或连接]
    C -->|挖洞或填补| F[Voxel 计算变化单元与连通片]
    D --> H[在暂存数据中更新连接与支点]
    E --> H
    F --> H
    H --> I[静载复核与 Destruction 脱落分组]
    I --> J{允许提交且版本仍有效}
    J -->|否| K[丢弃计划并返回原因]
    J -->|是| L[服务端提交占位、形状、连接与残件记录]
    L --> M[更新碰撞和刚体并同步两端]
    M -->|有效撞击进入下一物理步| E
```

### 3.1 数据约定

- **身份与坐标**　游戏分配稳定的构件、连接、片段和刚体 ID。数组下标只在单次计算内有效。构件保存局部基准与姿态，接头绑定局部位置。按 [空间约定](modules/math/README.md) 使用右手系、+Y 向上、米、秒、弧度。球面局部上方沿地表法线，UE 换基用 `GalaxyHavenGameplay/Private/GameToolsSpace.h`，先处理原点差。体素索引为有符号整数，格长由调用方给定。
- **占位与连接**　一个构件可占多个槽位。占位用于检查互斥，承重接头用于传力，二者分别记录。相邻或贴合不自动产生接头。地基通过有效地面接触成为固定点，落石和残件不能充当固定点。首版保持相邻地基独立承重。
- **形状与归属**　完整构件先对应一个节点。局部编辑后，每个独立连通片对应一个节点。每个存活片段只属于静态结构或某个动态残件组。主动删除的材料不生成脱落组。动态残件释放原静态占位，但实际碰撞仍可阻挡放置。
- **提交与重试**　按会话、玩家和操作编号去重，重试先查已处理结果。服务端复核目标 ID、瞄准、距离、遮挡和涉及的地形、建筑、库存版本。过期、非法、越权或冲突均不扣料、不改世界、不发成功事件。无实际变化不递增世界版本。客户端只提交意图，不指定成功结果或脱落清单。
- **重建**　补洞只添加缺失材料，补柱只创建新支撑。已脱落物不会自动归位。再次固定需要显式放置并复核。若整场重置，切换场景代次，丢弃旧的网络包、异步网格结果和物理回调。

### 3.2 支撑判定的顺序

1. 在同一快照上批量应用删除、断边或新增，更新真实接触。地形变动先等权威碰撞就绪，再复查受影响地基的接触点。
2. 从全部有效固定点沿完好连接搜索。排除无支撑片段后，对剩余构件按游戏已有方向传力，检查载荷、单支点弯矩和地基接触区。失效时明确断开对应接头或撤销固定点，再算连通性。每轮必须有新失效才继续。
3. 保留脱落部分内部仍完好的连接，按最终图分组。**搭建**若会造成失稳，拒绝试放。**拆除或损伤**允许失稳，提交时才把脱落组移出静态图。已有静载规则返回失效构件时，由游戏明确哪些连接断裂，避免直接把整组内部连接全部删掉。
4. 每个脱落组生成一份可追踪的残件记录。先用组合碰撞体承载整片，细小视觉碎屑由客户端表现。强撞击汇总到下一物理步处理，按目标去重，避免碰撞回调递归修改场景。

## 4. GameTools 任务表

以下是建议的文件和接口职责，均位于 `modules/<模块名>/`。首次创建模块的任务同时完成第 7 节的接线。T 类任务只写示例与集成测试，业务编排不进入公共头文件。

| 编号 | 前置 | 交付物 | 最小验收 |
| --- | --- | --- | --- |
| D1 | 无 | **已验证** · [analyze_support](modules/destruction/include/gametools/destruction/support.hpp) 输入节点、固定点、带 ID 的无向连接和本批断边，返回状态与有序脱落组 | [桥面及边界测试](modules/destruction/tests/support_test.cpp) 覆盖第 5.1 节 D1 算例。稳定图返回成功和空组，非法输入单独拒绝 |
| B1 | 无 | **已验证** · [plan_placement](modules/building/include/gametools/building/placement.hpp) 输入局部瞄准点、旋转后的候选、接头类型、支撑与占位，输出选中位置、占位、拟建接头或拒绝原因 | [放置测试](modules/building/tests/placement_test.cpp) 覆盖球面及相邻半径、等距按 ID 决胜、最近点选择、预览与复核一致、多槽冲突整笔拒绝、无支撑和单项非法输入 |
| T1 | D1、B1 | **已验证** · [双支点桥面](examples/build_bridge.cpp) 从空场逐件放置，按实际脱落组清场，原址重建后主动拆柱 | [联合测试](examples/README.md#双支点桥面联合验证) 覆盖占位冲突和失效支撑拒绝、修复、移交后重算、旧 ID 失效及两次精确分组 |
| V1 | 无 | **已验证** · [分块接口](modules/voxel/include/gametools/voxel/chunk.hpp) 换算三轴块坐标、块内坐标与线性索引，区分内容变化和网格刷新 | [单元测试](modules/voxel/tests/chunk_test.cpp) 覆盖负坐标、块长 1、非法块长、极值溢出、跨原点往返和六面边界去重 |
| V2 | V1 | **已验证** · [plan_edits 和 apply_edits](modules/voxel/include/gametools/voxel/edit.hpp) 预览或整批填充、清除、换料，返回前后值、内容变化块和刷新块 | [编辑测试](modules/voxel/tests/edit_test.cpp) 覆盖开洞与修补、重复合并、空差量不刷新，以及冲突、越界和坐标溢出时整批拒绝且原数据不变 |
| V3 | V2 | **已验证** · [label_components](modules/voxel/include/gametools/voxel/components.hpp) 按六面邻接标记完整构件，返回每格归属和各片格数 | [连通片测试](modules/voxel/tests/components_test.cpp) 覆盖切断细颈、补回连片、棱角分离、跨刷新范围绕行、极值坐标与不完整数据拒绝 |
| T2 | T1、V3 | **已验证** · [跨块切墙](examples/cut_wall.cpp) 把 V3 片段、锚点和接头转换为 D1 输入，演示开洞、修补、切断与残件移交 | [联合测试](examples/README.md#跨块切墙联合验证) 按第 5.2 节逐格对照静态成员、主动删除格和各脱落组，验证单锚、双锚、接触失效与移交后重算 |

**D1 的实现起点**　用只读视图传入普通数据。校验 ID、端点与断边引用后，在临时邻接表中过滤本批断边。用多源广度优先搜索标记可达节点，再遍历未标记节点收集分组。组内按 ID 升序，组间按最小 ID 升序。遍历为 `O(V+E)`，映射、排序和工作区成本另计。不要绑定体素、材料、引擎或静载参数。

**B1 的首放规则**　调用方提供地表接触是否有效，以及构件是否允许直接锚定。两项都满足时允许无接头首放。普通构件必须有兼容且通向有效支撑的接头。选取吸附位置后，收集该姿态下所有有效接头，避免漏掉第二个支点。试放通过后仍需在调用方做场景重叠和静载复核。

**T1 接线**　调用方为新构件分配节点 ID。B1 的 `candidate_id` 标识候选姿态，不能直接当作重建后的节点 ID。成功时把 `slots` 记入试验场景的占位集合，`anchored` 决定是否加入固定点。每个 `Joint{id, node}` 对应 D1 的连接 `{id, 新节点 ID, node}`，示例自行保证接头 ID 在图内唯一。拒绝时场景快照保持不变。

**V2 接入 V1**　调用方提供 `Region{origin, extent}` 和 X 最快的连续材料数组，编号 0 为空。先验证整批请求并合并重复写入，只把前后值确实不同的单元坐标传给 `affected_chunks`。`chunks.changed` 对应内容变化块，`chunks.refresh` 还包括面邻块。空差量不刷新，遇到 `std::nullopt` 则放弃整批，保留原快照。

**V3 接入 V2**　在暂存数组上调用 `apply_edits`，成功后把完整构件的区域和最新材料传给 `label_components`。确认数据齐全才传 `RegionCoverage::Complete`，缺块时传 `Incomplete` 并等待数据补齐。[切墙测试](modules/voxel/tests/components_test.cpp)已确认 13 格开口墙仍连通，补回后有 15 格，清除中列后分为两片各 6 格。

**T2 衔接 V3 与 D1**　读取接触格在材料数组对应位置的 `labels[i]`。标签为 0 时撤销该接触。标签 k 对应 `sizes[k - 1]` 个实心格，由示例将同一构件的同一标签映射到一个 D1 节点。标签只在本次结果中有效，重新标记后要复核锚点、接头与片段 ID。跨构件只保留显式接头。脏块限定网格更新范围，支撑搜索必须覆盖可能受影响的整片结构。按第 5.2 节对照逐格遍历，分别验证单锚、双锚和残件移交后的修补。

**G4 接入 T2**　示例在右墙格 `(2,1,0)` 接了一个无独立支撑的挂件，墙体格数单独统计。接触格仍在时，挂件随所属片段一起保留或脱落。挖掉接触格则挂件单独脱落。按整次操作前后的静态材料差异计算刷新范围，覆盖主动编辑和移交清空的格子。只挖左下锚点格就可能使左右两块都发生变化。

## 5. 可直接转成测试的样例

### 5.1 双支点桥面 · D1、T1

这是抽象连接图，专测连通和分组。两个固定点属于同一试验结构。游戏里的静载测试另用原型房屋。

```text
        桥面 30 ──c── 桥面 40
           b             d
        左柱 20        右柱 50
           a             e
        固定 10        固定 60

节点 = [10, 20, 30, 40, 50, 60]    固定点 = [10, 60]
连接 = [a(10,20), b(20,30), c(30,40), d(40,50), e(50,60)]
```

每行从完整图独立开始，断边列是本次求解时全部失效的边。外层数组表示分组，内层为一同运动的节点。

| 变化 | 期望脱落组 | 防止的问题 |
| --- | --- | --- |
| 无，或仅断 b | `[]` | 忽略右侧支点 |
| 同时断 b、d | `[[30,40]]` | 把相连桥面拆成两个刚体 |
| 同时断 b、c、d | `[[30],[40]]` | 把已分开的两片合在一起 |
| 断 a、e | `[[20,30,40,50]]` | 忽略远端的连锁脱落 |
| 主动删除 20，先移除 a、b，再断 d | `[[30,40]]` | 把主动拆掉的柱子重复生成残件 |
| 清空固定点，保留所有节点和边 | `[[10,20,30,40,50,60]]` | 硬编码某个节点永远固定 |

空图成功返回空组。重复断同一条有效边按一次处理。重复节点或连接 ID、缺少端点、未知固定点或断边 ID、自环均拒绝，不给部分结果。交换输入顺序不改变分组。校验成功和失败路径的输入都不变。

T1 按时间顺序验证。先在有效地表放置 10、60，再放两根柱，装两片桥面并连接中缝。断 b → 修复 b → 断 d，三步都不落。再断 b，移交一组 `[30,40]`。移除该组及其关联边、槽位和断边记录后，场景应与刚搭完两根柱时完全相同，重算为空。原址重建桥面 31、41，使用新接头 B、C、D，旧节点 ID 不再有效。主动拆 20 仍稳定，再拆 50 时只落 `[[31,41]]`，最终场景应与只放好两座地基时相同。

### 5.2 跨块切墙 · V1 至 T2

- **块索引**　块长 16 时，各轴按向下取整划分。单元 `-17,-16,-1,0,15,16` 依次映射为 `(-2,15),(-1,0),(-1,15),(0,0),(0,15),(1,0)`，括号内为块号、块内位置。仅改 `(-1,5,5)` 时，内容只变块 `(-1,0,0)`，六面网格还需刷新块 `(0,0,0)`。
- **输入**　墙占 `x=-2…2, y=0…2, z=0` 共 15 个实心格，仅 `(-2,0,0)` 有地面锚点。这里的块坐标沿用上一例，墙的支撑只检查六面连通。
- **开口与修补**　清除 `x=0` 下方两格，剩 13 格经顶排连通，无脱落。补回两格恢复 15 格。重复补没有变化。
- **切断**　从完整墙清除 `x=0` 整列。左侧 6 格仍固定，右侧 6 格成为一个残件，删除 3 格。锚点留在左侧，原右侧接头不得跨空隙继续传力。核对 `15 = 6 + 6 + 3`。在右下角预先加第二个有效锚点再切一次，两侧均应保留。
- **重新连片**　双锚墙补回中列，恢复单个 15 格静态片。将两个锚点和幸存接头都映射到新片段，旧片段 ID 失效。单锚墙若右片已移交，补列后静态部分只有 9 格。
- **反例**　从完整单锚墙只挖掉唯一锚点所在格，撤销该锚点，剩余 14 格仍互连但整体脱落。把墙和锚点沿 X 平移一个块长再运行，分组形状不变。

## 6. GalaxyHaven 联机任务表

G 类任务切换到游戏仓库执行。以下是接入顺序，前置栏包含其他仓库的依赖。每项随功能补自动化或可复现的联调步骤。

| 编号 | 前置 | 交付物 | 一服双端验收 |
| --- | --- | --- | --- |
| G1 | T1 | 给构件、接头和地基分配稳定 ID。适配现有放置与静载计算，接入 B1、D1。完成服务端创建地基、柱、墙、梁和屋顶，双端预览和复制 | 甲乙抢同一角位，只有一个成功。重发成功请求无新增。过期预览、被角色阻挡、悬空和过载均拒绝。两端可踩上已建地基 |
| G2 | G1 | 服务端拆件、断接头、复查地形接触点，按组释放残件并复制形状与运动。增加清理和原址重建 | 两根对角柱支撑屋顶，拆一根后按原型弯矩规则失稳。另起一轮挖空地基一侧使整组失稳。邻接独立地基不受牵连。原位有残件阻挡时拒绝，清理后可重建 |
| G3 | G2 | 补齐晚加入和缺失增量恢复。以权威快照版本为起点衔接后续变化，按 ID 应用创建、更新、移除 | 乙在甲建造、拆柱后加入。追平后两端的静态 ID、连接、残件归属与服务端一致。忽略旧增量，缺版本则补齐。碰撞无重影 |
| G4 | G3、T2 | 先只让一类墙可局部编辑。把命中转换到墙体局部格，用连续扫掠体选格，接入增删、接头重映射、网格和权威碰撞 | 甲切出门洞，乙能穿过。玩家站在洞内时补洞失败，离开后补洞成功且无法穿过。切断后两端均只看到一份残片 |
| G5 | G4 | 从墙内编辑扩展到连续铺设、框选填充和擦除，支持在已有结构上延伸墙面、加支撑、再切割。按变化块同步最终材料值和片段归属 | 跨块拖建与从支撑端分次点建得到相同形状。中间一格冲突整笔拒绝。先加支撑再切断与直接切断得到不同且正确的脱落结果。晚加入者也能穿过已打开的洞 |
| G6 | G5 | 爆破用球形范围生成编辑批次，冲击用服务端确认的接触和冲量生成断边批次。强度、半径与冲击上限由游戏配置 | 同一构件在一次爆破中只结算一次。残件砸断邻墙接头触发第二次掉落，低于阈值不触发。限制每步处理量，超出部分排队 |
| G7 | G6 | 绞盘绑定两个局部命中点，服务端驱动物理约束。超载断接头沿用 G6。目标分片后重新定位命中点或释放约束 | 拖走残墙后另一名玩家能原址建造。锚点被切掉、目标被清理或操作者离线时解除牵引，旧约束不能拉到新物体 |

**落地细节**

- 第一阶段沿用建造原型的免费放置，无需提前设计材料经济。若启用材料消耗，调用方在库存副本上试算 [gametools::inventory::apply_batch](modules/inventory/include/gametools/inventory/batch.hpp)，复核后与建筑一起提交。可用游戏仓库 `docs/building.md` 的并发算例，双方各 10 份、消耗 4 份，最后为 6 和 10。残件坠落不重复发材料。
- 首次切割时才把可编辑墙转换为局部单元，保留外部构件 ID。转换后以单元数据为形状依据，替换完整墙的碰撞和占位。局部修补在墙内按格检查，整墙槽位限制另一面整墙重复放置。切割前后都对接现有静载规则，明确剩余片段的质量与有效支点，不能让断开的墙片各自继承整墙质量。
- 客户端可以预测外观。实际通行、撞击和任务结果按服务端状态判断。网格或碰撞重建期间标记待就绪区域，拒绝基于旧碰撞的操作。晚加入先取得形状、静态归属和动态组，再应用更新。比较逻辑版本与状态摘要，不要求两端每帧物理浮点值相等。
- 延后处理跨地基传力、任意角度实体切割、动态残件再次切割、燃烧、洪水与磁盘存档。先把一面可编辑墙和一座可坍塌的房屋验收通过。

## 7. 每项任务怎么验证

### GameTools

1. 参照 [现有接口](modules/inventory/include/gametools/inventory/transfer.hpp) 和 [测试](modules/inventory/tests/batch_test.cpp)。例如 D1 新建 `modules/destruction/include/gametools/destruction/support.hpp`、`src/support.cpp`、`tests/support_test.cpp`，后两项相对模块根目录。命名空间用 `gametools::destruction`。README 和注释用中文，说明输入范围、单位、错误、内存归属及复杂度。
2. 在 [模块清单](cmake/Modules.cmake) 登记 `Destruction`，在 [根 CMake](CMakeLists.txt) 调用 `gametools_module(Destruction modules/destruction/src/support.cpp)`。沿用现有头文件安装和聚合库机制。模块对象目标默认只能看到自身头文件，不隐式依赖 Math。
3. 在 [测试注册](tests/CMakeLists.txt) 按目标存在性注册 `destruction.support` 和链接聚合库的最小示例。在 [示例工程](examples/CMakeLists.txt) 验证安装包。T1、T2 仅在所需目标齐全时注册。覆盖成功、拒绝、边界和状态不变，Release 不能只依靠 `assert`。
4. 新模块默认启用会改变原有单模块命令。同步更新根 README、模块 README、[示例说明](examples/README.md) 及涉及的 [构建回归](tests/build_regression.cmake)。验证全开、仅新模块、关闭新模块和老模块独立构建。仅启用一个模块时显式关闭清单中所有其他模块。

在 GameTools 根目录执行。第一条包含编译、CTest 和安装。新增模块或修改构建系统时再跑第二条。

```sh
cmake -P build.cmake
cmake -P tests/build_regression.cmake
```

以下按 Windows PowerShell 验证全量安装包。Linux 将 `Win64` 换成 `Linux`。单模块检查按实际安装目录替换路径，并使用独立的示例构建目录。

```powershell
cmake -S examples -B build/example -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/Release/lib/cmake/GameTools"
cmake --build build/example --config Release
ctest --test-dir build/example -C Release --output-on-failure --no-tests=error
```

修改算法后，可用[独立验证工程](tests/verification/README.md)对照安装包。全量包需要 Python 3 生成 B1 和 V1 的参考数据。常规 CTest 独立保留固定算例与 B1 球面枚举。

```powershell
cmake -S tests/verification -B build/verification/out -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/Release/lib/cmake/GameTools"
cmake --build build/verification/out --config Release --parallel
ctest --test-dir build/verification/out -C Release -V --no-tests=error
```

### GalaxyHaven

在游戏仓库按当时的 README 运行下列 Windows 命令，并按改动补验对应的 Client、Server 构建目标。联调用一个专用服务端和两个独立客户端。检查 `Saved/Logs/NetDebug-*/` 内三端日志，记录操作编号、裁决、版本、脱落组、碰撞就绪和最终状态。已有地形回归可用 `Automation RunTests GalaxyHaven.Network.Terrain`，搭建和破坏需要新增联机用例。

```powershell
python Tests/check_layout.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Scripts/workspace.py run multiplayer --seed 2026
```

两个仓库分别管理版本。游戏工程不复制 GameTools 源码。正式更新 `dependencies.yaml` 前先确认目标提交已推送。不要为切换依赖重置平级工作树。

### 高频路径

先记正确性基线，再优化。Release 下分别测一次预览、断开一条边、跨块切割和大组脱落。报告机器、编译器、输入规模、重复次数、耗时中位数与 P95、临时内存或分配次数。游戏端另记受影响块数、激活刚体数、服务端帧耗时与同步字节数。没有测量条件时写清范围，不承诺帧率。优化后用相同输入对照全量遍历，不能漏掉远端脱落。

## 8. Agent 交接

依赖以任务表为准。GameTools 的验证记录对应本地工作树。进入 G1 前先检查游戏工程实际引用的库版本是否包含所需接口。每次只领取明确的任务，若前置缺失，先指出缺哪项产物和对当前工作的影响。

完成后在本节追加一行记录，或在无权写入本仓库的会话中返回同样内容。区分**待做、已实现未验证、已验证、受阻**。只完成代码或单元测试时不能宣称联机效果已验证。

| 任务 | 状态 | 仓库与变更文件或提交 | 已跑命令与结果 | 未验证项、限制及下一步 |
| --- | --- | --- | --- | --- |
| 初始基线 | 已验证 | GameTools 原有 Inventory、Math | 2026-12-18 Win64 Release，`cmake -P build.cmake`，6/6 通过并安装 | D1 接入前的工作树 |
| 大纲校对 | 已验证 | 本文第 4 至 6 节 | 2026-12-18 用独立脚本复算桥面分组、墙体格数与块索引，检查 14 项任务依赖 | 只核对样例和计划 |
| D1 | **已验证** | GameTools [结构破坏模块](modules/destruction/README.md)、[示例](examples/support.cpp)、CMake 注册及构建回归 | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 8/8，安装示例 3/3。仅结构破坏、仅背包、仅数学、关闭结构破坏及各自安装示例均通过。`cmake -P tests/build_regression.cmake` 通过 | 仅验证纯 C++ 连通性与分组。未做静载、UE 联调或其他平台验证。下一项 B1 |
| B1 | **已验证** | GameTools [建造模块](modules/building/README.md)、[示例](examples/placement.cpp)、CMake 注册及构建回归 | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 10/10，安装示例 4/4。四个单模块、关闭建造及各自安装示例均通过。`cmake -P tests/build_regression.cmake` 通过 | 单独验证纯 C++ 放置规则，与 D1 的联合验证见 T1 |
| T1 | **已验证** | GameTools [桥面示例](examples/build_bridge.cpp)、[聚合库测试](tests/CMakeLists.txt)、[安装示例](examples/CMakeLists.txt) | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 11/11，安装示例 5/5。仅建造与结构破坏 5/5，安装示例 3/3。`cmake -P tests/build_regression.cmake` 通过 | M1 完成。仅验证纯 C++ 规则，未测 UE、联机、静载或其他平台。主线 G1，库内可并行 V1 |
| V1 | **已验证** | GameTools [体素模块](modules/voxel/README.md)、[示例](examples/chunk.cpp)、CMake 注册及构建回归 | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 13/13，安装示例 6/6。仅体素 2/2，安装示例 1/1。五个单模块、全量、仅建造与结构破坏、关闭体素共八种组合通过。`cmake -P tests/build_regression.cmake` 通过 | 仅验证分块、索引与刷新范围，未做材料编辑、网格生成或其他平台验证。下一项 V2 |
| V2 | **已验证** | GameTools [编辑实现](modules/voxel/src/edit.cpp)、[单元测试](modules/voxel/tests/edit_test.cpp)、[示例](examples/edit.cpp)、CMake 注册及重装回归 | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 15/15，安装示例 7/7。仅体素 4/4，安装示例 2/2。关闭体素 11/11，安装示例 5/5。八种组合均通过，`cmake -P tests/build_regression.cmake` 通过 | 第 5.2 节已核对材料变化与刷新范围。下一项 V3 连通片，T2 再验证脱落。未验证引擎、联机或其他平台 |
| V3 | **已验证** | GameTools [连通片实现](modules/voxel/src/components.cpp)、[共用区域校验](modules/voxel/src/region.hpp)、[单元测试](modules/voxel/tests/components_test.cpp)、[示例](examples/components.cpp) 与 CMake 注册 | 2026-12-18 Win64 Release，`cmake -P build.cmake` 全量 17/17，安装示例 8/8。仅体素 6/6，安装示例 3/3。关闭体素 11/11，安装示例 5/5。全量、五个单模块、仅建造与结构破坏、关闭体素共八种组合通过，`cmake -P tests/build_regression.cmake` 通过 | 已核对第 5.2 节的单元归属和片大小。下一项 T2 验证锚点、接头和残件移交。未验证引擎、联机或其他平台 |
| T2 | **已验证** | GameTools [切墙示例](examples/cut_wall.cpp)、[聚合库测试](tests/CMakeLists.txt)、[安装示例](examples/CMakeLists.txt) 与说明 | 2026-12-18 Win64，`cmake -P build.cmake` Release 全量 18/18，安装示例 9/9。仅结构破坏与体素 Release 和 Debug 均为 9/9，安装示例均为 5/5。共 11 种 Release 模块组合通过，`cmake -P tests/build_regression.cmake` 通过 | GameTools 的 7 项已验证。未验证静载、UE 碰撞与物理、联机或其他平台。下一项为 GalaxyHaven 的 G1，G4 再接入切墙 |
| B1 修复与七项回归 | **已验证** | [距离比较](modules/building/src/placement.cpp)、[边界与隔离测试](modules/building/tests/placement_test.cpp)、[独立验证工程](tests/verification/README.md)、示例 UTF-8 编译选项 | 2026-12-18 Win64，Release 全量 CTest 18/18、安装示例 9/9。12 种 Release 组合及各自安装示例通过，Building 单模块 Debug 2/2。安装包独立对照与计时 13/13，构建缓存、快速浮点、共用目录重装回归通过 | 仍为 7/14。已验证本机纯 C++ 规则，未验其他平台、引擎或联机。下一项 G1 |

**B1 修复复验**　原先先算三维距离再比较，开方和中间运算的舍入可能改变边界与平局。改为优先比较平方距离，接近边界或数值超出安全计算范围时按原始坐标精算。1,626 组精确球面样本中，失败从 249 组降为 0 组。分项统计中，球面误拒 132 次、等距选错 117 次、半径外误接纳 117 次均归零，三项有重叠。另用 [Python 任意精度整数](tests/verification/checks/generate_distance.py)生成 7,083 组样本，[双序验证](tests/verification/checks/distance.cpp)共 14,166 次，结果一致。

**B1 用例隔离**　每个非法输入用例从已确认可放置的快照开始，只改变待测项。半径、瞄准点和候选坐标分别检查，两个三维点逐轴覆盖正负无穷和 NaN。在独立副本分别删除这三项校验，测试依次失败 5、9、9 次。另去掉非零瞄准点的一个交叉项，双序等距用例也能检出。

**构建与示例**　12 种 Release 组合包括全量、五个单模块、仅背包与数学、仅建造与结构破坏、仅结构破坏与体素，以及分别关闭建造、结构破坏或体素。连同建造单模块 Debug，核对 13 份安装清单共 87 条 SHA-256。全量安装的放置、搭桥和切墙示例各连续通过 10 次。仅建造安装包的独立对照和计时 3/3 通过。MSVC 的安装示例与仓库内测试统一使用 UTF-8，已检查两份切墙程序的中文错误信息。

**T2 补充证据**　全量和仅启用两个依赖时，分别运行仓库内的 `aggregate.cut_wall` 和安装包的 `cut_wall`。缺少任一依赖时核对两处都未注册。双模块安装示例用 `ctest -R "^cut_wall$" --repeat until-fail:10` 连续通过 10 次。固定场景同时覆盖原点和平移一个块长的位置，核对冲突与数据不全时原场景不变、重复补洞保留 ID、移交后不重复脱落，以及静态材料最终刷新范围。

**T2 穷举对照**　在原点对 15 格墙的 32,768 种切除子集分别跑单锚和双锚。共 65,536 组通过，60,150 组产生脱落，54,618 组挂件脱落。逐格遍历与片段支撑图的静态成员、删除格和脱落组一致，每个初始成员恰好归入一个集合。[切墙示例](examples/cut_wall.cpp)用 `--exhaustive` 运行穷举，常规 CTest 只跑固定场景。

**T2 本机测量**　Intel Core Ultra 9 285K，MSVC 19.38.33145，Win64 Release。15 格单锚墙清除中列 3 格，得到两片各 6 格，连挂件共 3 个节点、1 条接头。[计时程序](tests/verification/benchmarks/t2.cpp) 计时批量编辑、标记、栈上建图和支撑求解。单线程预热 32 轮、计时 501 轮，中位数 0.8 µs、P95 0.8 µs，另测一次普通 `operator new` 共 25 次，其中临时分配 18 次。未计入示例的集合构造、逐格对照、残件移交、结果销毁和引擎开销。

**V3 补充证据**　以局部曼哈顿距离建立邻接关系，用 Warshall 传递闭包独立计算归属。穷举 5 种区域形状的 110,592 种占据组合，分别在零点、跨原点、最小坐标和末格位于最大坐标的区域验证，442,368 次调用的逐格标签、各片格数和输入状态全部一致。共用区域校验后也复跑了 V2 的 151,648 次对照，全部通过。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖 4,096 格的实心、细颈、切断、棋盘格和全空五种形状。可复跑[独立对照](tests/verification/checks/v3.cpp)和[计时程序](tests/verification/benchmarks/v3.cpp)。

**V2 补充证据**　独立参考程序扫描完整区域，按六个相邻单元计算刷新块。共 37,912 组输入，含成功 23,332 组、越界 864 组和冲突 13,716 组。正逆序各跑预览和提交，共 151,648 次调用，差量、块集合和输入状态均符合预期。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖跨 8 块的填充、重放、冲突、预览清除和实际清除。可复跑[独立对照](tests/verification/checks/v2.cpp)和[计时程序](tests/verification/benchmarks/v2.cpp)。

**V1 补充证据**　用 Python 任意精度整数计算参考结果，4,289 条对照全部通过，其中拆分 739 条、还原 1,213 条、刷新范围 1,574 条、线性索引 446 条、逆向索引 317 条。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖单格换算及 4,096 格的两种刷新场景。可复跑[独立对照](tests/verification/checks/v1.cpp)和[计时程序](tests/verification/benchmarks/v1.cpp)。

**T1 补充证据**　全量和仅启用两个依赖的构建都注册了 `aggregate.build_bridge` 与安装包的 `build_bridge`。只启用建造、只启用结构破坏、两者都关闭时，均确认联合测试未注册，其他可用测试通过。双模块安装示例用 `ctest -R "^build_bridge$" --repeat until-fail:10` 连续通过 10 次。本次只增加示例和测试，未改 B1、D1 算法或公开接口。

**D1 补充证据**　按 Warshall 传递闭包穷举 0 至 4 个节点的 11,895 种简单图状态与固定点组合，连同节点排列、边方向和重复断边共对照 281,259 次，结果全部一致。[本机性能记录](modules/destruction/README.md#本机测量) 覆盖单边断开和大组脱落。可复跑[独立对照](tests/verification/checks/d1.cpp)和[计时程序](tests/verification/benchmarks/d1.cpp)。

**B1 补充证据**　用整数平方距离和有序容器作独立对照，覆盖 73,728 种位置、朝向、半径、接触、锚定与冲突组合。置换候选、接头和占位顺序后共对照 147,456 次，结果全部一致。[本机性能记录](modules/building/README.md#本机测量) 覆盖放置成功、单槽冲突及 64 个同朝向候选同时等距。可复跑[独立对照](tests/verification/checks/b1.cpp)和[计时程序](tests/verification/benchmarks/b1.cpp)。
