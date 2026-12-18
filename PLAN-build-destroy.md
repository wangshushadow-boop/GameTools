# 自由搭建与破坏 · Agent 技术大纲

> 临时工作稿 · 2026-12-18 · 适用仓库为 GameTools 和平级的 GalaxyHaven。已验证 14/14 项，包含 GameTools 的 7 项与 GalaxyHaven 的 G1 至 G7。进度和验证范围见第 8 节，接手时以当前代码、测试和各仓库的开发约定为准。

**目标体验**　两名玩家在同一颗星球上搭起一间房。甲在墙上切出能通行的门洞，乙加柱加固，再从外面拆梁、挖空地基。没有失稳的部分继续承重，脱离的部分成片下落，可以撞坏另一面墙、被绞盘拖走。清理现场后，玩家可以在原处重新搭建。

参考 [Aftershock 试玩研究](docs/aftershock.md) 中的局部开口、成片脱离与残件交互。下面的算法是本项目的设计选择，原作内部实现未知。

## 1. 从哪里开始

**M1 至 M4 均已完成本机验收。** 在 GalaxyHaven 按 B、T 选择绞盘，左键选择两个挂点，按 R 收绳或暂停，按 X 解除。已用一服双端验证拉断接头、拖走残墙、另一名玩家原址重建，以及挂点切除、清理残件和玩家离线后的释放。

| 里程碑 | 玩家或测试者可以验证什么 | 所需任务 |
| --- | --- | --- |
| M1 规则可测 · 已验证 | 搭双支点桥面，断一处仍连通，修回后再拆，最后整片脱落 | D1、B1、T1 |
| M2 联机搭拆 · 已验证 | 两人抢同一位置只有一人成功。拆柱、挖地基会使结构失稳，清场后可重建。晚加入与缺失更新恢复后两端状态一致 | G1、G2、G3 已验证 |
| M3 局部改形 · 已验证 | 从地基起墙，跨块铺设和框选。加柱后切割，残墙按支撑分组。晚加入者也能穿过已开的门洞 | V1、V2、V3、T2、G4、G5 |
| M4 破坏后的互动 · 已验证 | 爆破、坠落撞击、绞盘共用已有结构和残件，不重复结算 | G6、G7 |

在 GameTools 复核时，先读 `AGENTS.md`、根 README 和目标模块 README。按第 7 节验证全量构建与安装，或按[跨块切墙联合验证](examples/README.md#跨块切墙联合验证)只构建体素与结构破坏模块。

复核 M4 时，可在游戏工程使用下面的指令。

```text
在 GalaxyHaven 复核 ../GameTools/PLAN-build-destroy.md 的 G6、G7。先读本仓库 AGENTS.md、
README 和第 2 节列出的代码。按第 7 节分别从新空服运行 Blast、Impact、WeakHit、
Tow、WinchAnchor、WinchLogout。对照第 8 节核实接头、残件、操作号、版本和三端摘要。
记录本次构建与联机结果，列出仍未验证的范围。
```

## 2. 代码边界和现有基础

| 位置 | 已有基础 | 这次扩展的职责 |
| --- | --- | --- |
| [GameTools](README.md) | [Math](modules/math/README.md)、[Inventory](modules/inventory/README.md)、[Building 的 B1](modules/building/README.md)、[Destruction 的 D1](modules/destruction/README.md) 与 [Voxel 的 V1、V2、V3](modules/voxel/README.md) 已实现 | 接收普通数据，返回放置计划、编辑差量、单元归属或失去支撑的分组。每个模块可独立构建和测试 |
| GalaxyHavenGameplay | 球面地形编辑、岩层断裂、地面碰撞，以及联机建造的吸附、静载、坍塌、残件运动与碰撞同步 | 转换坐标、构造计算输入、组合规则，提供无渲染环境也能运行的碰撞和共享逻辑 |
| GalaxyHavenServer | 专用服务端负责权威裁决 | 验证意图、检查版本、提交世界变化、裁定影响玩法的物理结果和同步范围 |
| GalaxyHavenClient | 输入、镜头、预览、表现 | 发送意图，显示拒绝原因，应用已确认结果，播放粉尘、声音和纯表现碎屑 |

**接手游戏任务时先定位这些代码。** 在 `../GalaxyHaven` 读 `AGENTS.md`、`README.md` 和目标代码。下表路径相对该仓库的 `Source/`。联机地形、静态建造、整组脱落和晚加入恢复已可用。后续只验收专用服务端与客户端联机。

| 入口 | 复用重点 |
| --- | --- |
| `GalaxyHavenGameplay/Public/Building/GHHomeBuilding.h`、`GalaxyHavenGameplay/Private/Building/GHHomeBuilding.cpp` | 构件状态、局部基准、旋转、地表采样、放置与拒绝原因。拆出可复用计算，射线和重叠查询留在游戏 |
| `GalaxyHavenGameplay/Private/Building/GHBuildRequest.cpp`、`GalaxyHavenServer/Private/GalaxyHavenServerModule.cpp` | 可靠请求按玩家角色和操作号去重。服务端复核版本、命中与占位后再提交，拒绝时不增加版本 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingSync.cpp`、`GHBuildingReplica.cpp`、`GalaxyHavenClient/Private/Tests/LateJoinNetworkTest.cpp` | 控制器分页发送快照。墙片按 8×8 块同步最终值，与归属一起校验后按 ID 合并。形状变化时撤下旧碰撞和模型 |
| `GalaxyHavenGameplay/Private/Building/GHWall.cpp`、`GHWallEdit.cpp`、`GalaxyHavenClient/Private/Tests/WallNetworkTest.cpp`、`GridSupportNetworkTest.cpp` | 地基边起墙、跨块连铺和框选共用局部格、批量编辑与连通片。原墙 ID 用于共享槽位，片段 ID 用于静载、接头与脱落。保留两端的形状、模型面积、实际通行和残件检查 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingDebris.cpp`、`GalaxyHavenClient/Private/Tests/CollapseNetworkTest.cpp` | 按最小成员 ID 标识组。首次复制成员和相对姿态，墙格取自已确认的建筑记录。地形版本就绪且静态碰撞撤下后激活组合碰撞，UE 复制运动 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingSupport.cpp`、`GalaxyHavenGameplay/Private/Tests/BuildingSupportTest.cpp` | 对角柱、单柱弯矩、地基接触区、过载、连续失效。保留既有判定，避免仅凭连通性判稳 |
| `GalaxyHavenGameplay/Private/Building/GHBuildingPhysics.cpp`、`GHBuildingImpact.cpp`、`GalaxyHavenClient/Private/Building/GHBuildingView.cpp` | 服务端按目标汇总接触，在下个物理步前批量断边，对新组只施加一次冲量。客户端仅生成预览和模型。配置见 `Config/DefaultGame.ini` |
| `GalaxyHavenClient/Private/Tests/BlastNetworkTest.cpp`、`ImpactNetworkTest.cpp` | 多盒爆破去重、真实残件撞击和高阈值对照。复核两端的构件、接头、模型、活动刚体与服务端逐版本摘要 |
| `GalaxyHavenGameplay/Private/Building/GHWinch.cpp`、`GHWinchPhysics.cpp`、`GHBuildingSync.cpp` | 按命中构件的局部坐标、原墙格和残件组定位绞盘。建筑提交时重定位，物理步前在挂点施加拉力，超载沿用撞击断边批次 |
| `GalaxyHavenClient/Private/Tests/WinchTowNetworkTest.cpp`、`WinchAnchorNetworkTest.cpp` | 双端拖墙与原槽重建、动态重挂、分片、擦除、操作重放及离线清理。按角色绞盘序号和建筑版本分开验收 |
| `GalaxyHavenGameplay/Private/Planet/GHTerrainSync.cpp`、`GalaxyHavenGameplay/Private/Planet/GHFallenRock.cpp` | 借鉴增量、确认、晚加入和刚体复制。保留现有地形密度场与网格生成 |

三个新模块之间不互相持有世界状态。由游戏或测试示例传递数据。只在确有复用需求时增加依赖，不建立全局世界管理器。材料表、工具参数、权限、网络、持久化和 UE 类型均留在调用方。

## 3. 一次操作的完整流程

```mermaid
flowchart TD
    A[客户端预览并发送操作意图] --> B[服务端去重并复核命中、权限和版本]
    B --> C{操作类型}
    C -->|搭建或替换| D[Building 计算吸附与占位]
    C -->|拆件或断接头| E[移除指定构件或连接]
    C -->|挖洞、填补或爆破| F[Voxel 计算变化单元与连通片]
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
| G1 | T1 | **已验证** · 给构件、接头和地基分配稳定 ID。适配现有放置与静载计算，接入 B1、D1。完成服务端创建地基、柱、墙、梁和屋顶，双端预览和复制 | 甲乙抢同一角位，只有一个成功。重发成功请求无新增。过期预览、被角色阻挡、悬空和过载均拒绝。两端可踩上已建地基 |
| G2 | G1 | **已验证** · 服务端拆件、断接头、复查地形接触点，按组释放残件并复制形状与运动。增加清理和原址重建 | 两根对角柱支撑屋顶，拆一根后按原型弯矩规则失稳。另起一轮挖空地基一侧使整组失稳。邻接独立地基不受牵连。原位有残件阻挡时拒绝，清理后可重建 |
| G3 | G2 | **已验证** · 补齐晚加入和缺失增量恢复。以权威快照版本为起点衔接后续变化，按 ID 应用创建、更新、移除 | 乙在甲建造、拆柱后加入。追平后两端的静态 ID、连接、残件归属与服务端一致。忽略旧增量，缺版本则补齐。碰撞无重影 |
| G4 | G3、T2 | **已验证** · 静态墙局部编辑。局部线段扫掠选格，批量增删、连通片标记、接头重映射、外露面网格及权威碰撞同步 | 甲切出门洞，乙能穿过。玩家站在洞内时补洞失败，离开后补洞成功且无法穿过。切断后两端均只看到一份残片 |
| G5 | G4 | **已验证** · 从地基起墙、跨块连铺、框填和框擦，支持延伸墙面、加支撑、再切割。按变化块同步最终材料值和片段归属 | 跨块拖建与从支撑端分次点建得到相同形状。中间一格冲突整笔拒绝。先加支撑再切断与直接切断得到不同且正确的脱落结果。晚加入者也能穿过已打开的洞 |
| G6 | G5 | **已验证** · 爆破用球形范围生成编辑批次，冲击用服务端确认的接触和冲量生成断边批次。强度、半径与冲击上限由游戏配置 | 同一构件在一次爆破中只结算一次。残件砸断邻墙接头触发第二次掉落，低于阈值不触发。限制每步处理量，超出部分排队 |
| G7 | G6 | **已验证** · 绞盘绑定两个局部命中点，服务端驱动物理约束。超载断接头沿用 G6。目标分片后重新定位命中点或释放约束 | 拖走残墙后另一名玩家能原址建造。锚点被切掉、目标被清理或操作者离线时解除牵引，旧约束不能拉到新物体 |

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

在游戏仓库按当时的 README 运行下列 Windows 命令，并按改动补验对应的 Client、Server 构建目标。联调用一个专用服务端和两个独立客户端。检查 `Saved/Logs/NetDebug-*/` 内三端日志，记录操作编号、裁决、版本、脱落组、碰撞就绪和最终状态。分别在新空服复跑 `GalaxyHaven.Network.Building`、`GalaxyHaven.Network.Collapse`、`GalaxyHaven.Network.Footing`、`GalaxyHaven.Network.Terrain` 和 `GalaxyHaven.Network.Planet`，两端使用 `Automation RunTests` 同时启动对应测试，均结束后再关客户端。键鼠建造用例 `GalaxyHaven.Network.PlacementInput` 使用一服一端。

切墙用例单开一服双端，种子 2026，三端加 `-GHTraceBuildSync`。两端同时运行 `Automation RunTests GalaxyHaven.Network.Wall`。按玩家 ID 区分角色，较小者为甲。两端都输出 `NetworkWall OK` 后再退出。按版本核对三端摘要和第 8 节的通行、阻挡及分组结果。另开一服一端运行 `GalaxyHaven.Network.DragWall`，验证鼠标快速拖动。

跨块建造分两轮，每轮使用新空服、种子 2026 和三端参数 `-GHTraceBuildSync`。第一轮双端运行 `GalaxyHaven.Network.GridSupport`，核对拖建、逐格点建、单格冲突和补柱前后的脱落结果。第二轮服务端加 `-GHBuildPageSize=1`，甲先运行 `GalaxyHaven.Network.GridBuild`，等 `NetworkGridBuild ready` 后再连接乙并运行相同测试。核对乙的首个版本、实际通行、补墙阻挡与两端的 `NetworkGridBuild OK`。无界面服务端的 `GalaxyHaven.GameTools.Grid` 前缀覆盖支撑和分块恢复，`GalaxyHaven.Server.HomeScene` 覆盖起墙与整笔拒绝。

爆破和撞击使用独立的三轮新空服。种子 2026，三端加 `-GHTraceBuildSync`。双端同时运行同名测试，依次为 `GalaxyHaven.Network.Blast`、`GalaxyHaven.Network.Impact` 和 `GalaxyHaven.Network.WeakHit`。最后一轮仅给服务端加 `-ini:Game:[/Script/GalaxyHavenGameplay.GHGalaxyGameState]:ImpactSpeed=100000`。核对两轮撞击日志都有 `impact source=3 target=2`，默认值入队且产生新版本，高阈值确实发生接触但不入队。无界面服务端跑 `GalaxyHaven.GameTools.Blast+GalaxyHaven.GameTools.Impact`，补验边界、整批回滚和超预算处理。单端输入仍用 `PlacementInput` 和 `DragWall`，加 `-HomeScreenshots` 可保存爆破预览与结果。

绞盘使用种子 2026 的三个新空服，三端加 `-GHTraceBuildSync`。两个独立图形客户端同时运行同名测试，玩家 ID 较小者为甲。

1. `GalaxyHaven.Network.Tow` 检查乙拉断墙脚并拖走残墙、甲原槽重建。乙重新挂到动态组并收绳后，甲清理旧组。核对两端 `NetworkTow OK`、版本 5、绞盘序号 10 和三端逐版本 CRC。
2. `GalaxyHaven.Network.WinchAnchor` 检查挂点从构件 2 转到片段 3，擦掉原格解除，补墙不复挂。核对伪造、同号重发和旧序号释放请求没有改动现场，两端最终版本 5、绞盘序号 7。
3. `GalaxyHaven.Network.WinchLogout` 等甲打印 `NetworkWinchLogout observed`、乙打印 `NetworkWinchLogout bound` 且乙测试成功后，直接关闭乙客户端。服务端应记录 `winch release`，甲输出 `NetworkWinchLogout OK`，版本仍为 2。

无界面服务端跑 `GalaxyHaven.GameTools.Winch` 检查墙格、合片、动态移交与拉力边界。一服一端跑 `Network.DragWall`，在爆破后继续检验 T、左键绑定、切换工具和 X 解除。加 `-HomeScreenshots` 可查看 `NetworkWinchBound.png`。

晚加入用例单独启动。按游戏 README 的“晚加入验收”先在甲端运行 `GalaxyHaven.Network.LateJoin`，等日志出现 `NetworkLateJoin ready` 再连接乙并运行相同测试。两端都输出 `NetworkLateJoin OK` 后再退出。乙应从版本 5 恢复到 7，再自动补回无人继续施工的版本 8，共恢复两次。另开两轮空服，分别验证乙连续拒绝快照后的明确错误、带地形修改和动态组重开后的双端降落。

撞击验收可直接执行游戏仓库的 `python Scripts/check_impact.py`，包括上述强撞、弱撞和无有效接触的反例。反例会在两端运行同一个 WeakHit 自动化，要求两端都因缺少权威接触证据而失败。脚本还检查服务端释放速度、接触对、阈值、是否入队、两名玩家与三端逐版本 CRC。爆破仍独立运行。

```powershell
python Tests/check_layout.py
python Tests/check_impact_runner.py
python Scripts/workspace.py build tools --locked
python Scripts/workspace.py build editor --locked
python Scripts/workspace.py run multiplayer --seed 2026
```

两个仓库分别管理版本。游戏工程不复制 GameTools 源码。正式更新 `dependencies.yaml` 前先确认目标提交已推送。不要为切换依赖重置平级工作树。

### 高频路径

先记正确性基线，再优化。Release 下分别测一次预览、断开一条边、跨块切割和大组脱落。报告机器、编译器、输入规模、重复次数、耗时中位数与 P95、临时内存或分配次数。游戏端另记受影响块数、激活刚体数、服务端帧耗时与同步字节数。没有测量条件时写清范围，不承诺帧率。优化后用相同输入对照全量遍历，不能漏掉远端脱落。

## 8. Agent 交接

依赖以任务表为准。GalaxyHaven 的 `dependencies.yaml` 已锁定远端可获取的 GameTools `faf26207e513cd2c693ea114f31a6fe2e97ed3e0`，包含 B1、D1 和 V1–V3。严格构建需将 `GAMETOOLS_ROOT` 指向该版本的干净检出。仅改了本计划也会触发脏工作树检查，应另建检出保留原有改动。游戏源码和测试需随依赖锁一起交付，客户端与服务端须同版更新。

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
| G1 联机建造 | **已验证** | GalaxyHaven 的 Gameplay、Server、Client、构建脚本和联机测试，见游戏 README 的“建造验收” | 2026-12-18 Win64，布局检查 11/11，`build tools` 通过 18 项库测试和 4 项游戏测试，`build editor` 成功。UE 5.9 一服双端完成五种构件放置、冲突与拒绝、请求重放和实际站立 | 8/14。实测使用编辑器服务端和两个独立图形客户端。未验证独立打包、其他平台和大规模快照。下一项 G2 |
| G2 联机拆除与坍塌 | **已验证** | GalaxyHaven 的 Gameplay、Server、Client、共享规则、服务端及联机测试，见游戏 README 的“建造验收” | 2026-12-18 Win64，布局检查 11/11，`build tools` 18+4 项通过，`build editor` 成功。UE 5.9 一服双端通过拆柱、挖地基、组合碰撞与运动、残件阻挡、清理和原址重建 | 9/14。游戏使用平级 GameTools 工作树。下一项 G3 验证晚加入与缺失增量恢复 |
| G3 晚加入与缺失增量恢复 | **已验证** | GalaxyHaven 的玩家控制器、建筑同步、按 ID 合并、场景碰撞、自动化测试与 README | 2026-12-18 Win64，布局 11/11，工具构建 18+4 项、Editor 构建、Client 和 Server 目标受影响模块均通过。一服双端验证晚加入、缺口恢复、旧包忽略、碰撞唯一与恢复后重建 | 10/14。完成 M2，下一项 G4。未做大规模联机压测、独立打包或跨平台验证 |
| G4 单类墙体局部编辑 | **已验证** | GalaxyHaven 的 GHWall、GHWallEdit、结构支撑、墙片碰撞与复制、客户端操作和网格、服务端复核、自动化测试、构建脚本与 README | 2026-12-18 Win64，GameTools 18/18、安装示例 9/9，游戏布局 11/11、工具 18+4 项、Editor 和 Client、Server 受影响模块通过。键鼠快拖与一服双端开洞、穿行、占位拒绝、补墙和残片移交通过 | 11/14。单类静态墙、直线扫掠。下一项 G5。未独立打包、跨平台或压测 |
| G5 连铺与框选增删 | **已验证** | GalaxyHaven 的墙格输入、射线和权威裁决、GHWall、GHWallEdit、GHBuildingReplica、GHBuildingSync、残件、自动化测试和 README | 2026-12-18 Win64，GameTools 18/18、安装示例 9/9，游戏布局 11/11、工具 18+4 项、Editor 和 Client、Server 受影响模块通过。服务端 10 项、双端施工与支撑、晚加入穿门、输入和 G1 至 G4 回归通过 | 12/14。单墙跨块，未独立打包或跨平台验证。下一项 G6 |
| G6 爆破与撞击 | **已验证** | GalaxyHaven 的 GHWall、GHWallEdit、GHBuildingImpact、GHBuildingPhysics、服务端裁决、配置、客户端输入与范围预览、自动化测试和 README | 2026-12-18 Win64，GameTools 18/18、安装示例 9/9，游戏布局 11/11、工具 18+4 项、Editor 和 Client、Server 受影响模块通过。双端爆破去重、残件砸断邻墙、高阈值保持固定及 G1 至 G5 回归通过 | 当时进度 13/14。未独立打包、跨平台或大规模压测 |
| G7 绞盘与残件牵引 | **已验证** | GalaxyHaven 的 GHWinch、GHWinchPhysics、角色与建造裁决、结构提交和断边、配置、客户端输入与显示、自动化和 README | 2026-12-18 Win64，GameTools 18/18、安装示例 9/9，游戏布局 11/11、工具 18+4 项、Editor 和 Client、Server 受影响模块通过。双端牵引重建、挂点分片与离线、单端键鼠及 G1 至 G6 回归通过 | 14/14。未完整链接或打包独立程序，未跨平台及大规模压测 |

### 8.1 复核后的修复与验收 · 2026-12-18

14 项任务的原始场景不变。本轮补齐复核报告中的 8 项，后文历次日志保留当时的版本、恢复次数和校验值。当前复跑步骤以第 7 节及游戏 README 为准。

| 复核项 | 当前行为与验证 |
| --- | --- |
| 1 · 依赖与文件 | 核对游戏 Git 文件清单并在独立检出复现工具、Editor 和联机验证。修复 UE 合并编译时构件尺寸常量和墙块列数与其他文件重名的问题。 |
| 2 · 同会话构件身份 | 增量和快照都检查已知 ID、类型、地基、姿态、深度、槽位、原墙、脱落组和已删记录。保留整墙首次转格的合法变化。验证单片、根片与子片同时移槽、复活、漏掉已删记录、版本回退均整批拒绝，之后有效快照仍可恢复。 |
| 3 · 撞击证据 | 开发自动化下启用 `-GHTraceBuildSync` 后，残件按目标复制权威峰值、阈值、版本和入队结果。两端不能仅凭墙未倒判定弱撞成功。反例只接受指定原因的失败。 |
| 4 · 绞盘挂点 | 地形中间批禁止选择新挂点并清空旧预览，仍能收绳、停绳和解除。无界面测试用真实未就绪标志模拟中间批，恢复版本后再选点。 |
| 5 · 同世界重开 | GameState 的生命周期界定会话，服务端有在线连接时不卸载。空服关闭后保留建筑和地形版本，按组根保存姿态、线速度、角速度与休眠状态。重新生成时丢弃旧异步结果，恢复成员与碰撞，按原始地形 CRC 接纳新玩家。无跨进程存档。 |
| 6 · 末笔和坏快照 | 中间页确认收件，末页确认已应用版本。缺最后一笔也立即重取快照。连续两次坏快照后只停止该连接的同步，禁止建造，显示重连提示。 |
| 7 · 施工范围 | 切补及连铺、框填、框擦都检查实际变化格心到角色不超过 12 米且相机与角色两条视线畅通。保留切补中心线检查。测试覆盖笔心合规但边格越界、局部单条视线遮挡和整笔拒绝不变性。 |
| 8 · 测试退出清理 | 家园测试使用独立种子地形，控制器与家园统一回收。先销毁库存组件触发早退，再在同一进程运行正常家园、取消生成、重开和降落，结束后恢复原始世界数据。 |

**构建与独立对照**　Win64 Release 的 `cmake -P build.cmake` 编译、安装及 18/18 测试通过。安装包正确性对照 7/7，游戏使用的安装包独立示例 9/9。示例和库均指定 MSVC 14.44.35207 工具集，系统默认 14.38 与该游戏库混用时链接失败。游戏布局 11/11、撞击日志判据 8/8。两个隔离的干净检出按 139 个游戏文件的 Git 清单验证，`build tools --locked` 通过 18+4 项，`build editor --locked` 成功。工作区 Editor 和 Win64 Development 的 Gameplay、Client 与 Server 受影响模块编译通过。无界面服务端 13 项通过。

**联机复核**　每轮使用新空服和种子 2026。以下目录名相对本机隔离检出的 `Saved/Logs/`，双端为独立 D3D11 客户端。

| 场景 | 观测结果 | 日志目录 |
| --- | --- | --- |
| 重开再加入 | 服务器重建后的网格 CRC 为 `15de69f4`，三端使用的初始地形 CRC 仍为 `2d8891fe`。两端都追平地形版本 1、建筑版本 11，建筑 CRC `fefcbcd8`。确认地基 3 和墙 4 同属组 3，底行五格、两个碰撞盒和两人落地。 | `NetFix14-pae0l1g4` |
| 首次加入、缺口、末笔 | 两页加入后再恢复两次，三端版本 5、7、8 的 CRC 分别为 `56bbd975`、`215f9055`、`a476f928`。重放 6 和 8 均被忽略，甲恢复 0 次，乙 2 次。 | `NetFix14-8wtfz0js` |
| 连续坏快照 | 甲正常落地。乙两次拒绝版本 0，停在 -1，没有角色，建造未就绪，收到重连提示。服务端记录一条预期拒绝错误。 | `NetFix14-bhr9rq1u` |
| 强撞、弱撞、无有效接触 | 3→2 峰值与阈值依次为 159852.1 / 18244.3、160061.4 / 2027149.3，分别入队和不入队。反例为 0 次合格接触，两端均明确报告 `MissingAuthorityContact`。三轮脚本核对逐版本 CRC 后全部通过。 | `NetImpact-Impact-ejuiwfz0`、`NetImpact-WeakHit-7hznyw5o`、`NetImpact-MissHit-k55py_ez` |

**联机回归**　共核对 25 个验收会话，其中一服双端 21 轮，另有无界面服务端、静载和两轮单端键鼠。18 轮运行于隔离的锁定构建，7 轮运行于游戏工作区。覆盖抢建、拆柱、地基、墙体与格表、爆破、牵引、交换分工、断线、地形和移动。无有效接触和连续坏快照按预期拒绝判定，其他用例要求成功。完成后逐文件比对，游戏工作区与临时检出的 139 项内容一致。游戏仓库仅登记新增文件名，工作仓库未提交或推送。

**额外修复**　首次 `Network.Planet` 的两端自动化启动相差约 6 秒，较晚一端仅观测到 295.6 厘米，错过远端跳跃。现在根据远端开始快跑的时刻延长折返采样，最多 16 段，原速度、距离和跳跃落地判据保持不变。正常启动 `NetFix14-kgm67w9m` 和乙端加 `-GHDelayPlanetInput` 延迟 8 秒的 `NetFix14-9ugryud4` 均通过。后者两端观测到远端位移 542.5、1019.2 厘米，均有起跳和落地。

**验证范围**　使用 Editor 专用服，未完整链接或打包独立 Client、Server，未做跨平台、规模压力、弱网、UE 单帧耗时及带宽测量。逐格射线复核增加的查询次数随实际变化格数增长。

### 8.2 各阶段原始验证记录

**G1 三端证据**　GalaxyHaven 本机日志目录为 `Saved/Logs/NetDebug-G1-0a4luuur/`。银河种子 2026，三端 H1 的地形生成器版本 2，地表种子 70435876，直径 200 米，364 个区块，初始 CRC 均为 `2d8891fe`。

| 日志 | 关键结果 |
| --- | --- |
| `Server.log` | 角色 0 操作 5 与角色 1 操作 1 都基于建筑版本 1 请求第 0 角。前者放置立柱 ID 2，重发返回同一 ID 和版本 2，后者过期拒绝。占用、无地基、缺支撑、过期空角和单柱过载均无新增 |
| `Client1.log`、`Client2.log` | 两端都记录 `rev=6 parts=6 collision=6`，构件为地基、两根对角柱、一墙、一梁、一屋顶。每件有独立碰撞和唯一模型。玩家 256、257 各自验证双方站在地基 ID 1 上，两个 `GalaxyHaven.Network.Building` 均成功 |

**G1 复测**　UE 5.9 Win64 Development 完成 Editor 构建，另在 Client 和 Server 目标分别用 `-Module=GalaxyHavenGameplay+GalaxyHavenClient`、`-Module=GalaxyHavenGameplay+GalaxyHavenServer` 编译受影响模块，未完整链接独立客户端和服务端程序。无界面 `GalaxyHaven.Server.HomeScene`、`GalaxyHaven.GameTools.Building`、静载 `GalaxyHaven.Chart.Structure` 通过。键鼠测试覆盖 B、1–5、R、左键提交与关闭预览。地形、移动双端回归通过。

**G2 三端证据**　GalaxyHaven 本机 `Saved/Logs/` 下各开一个空服和两个独立图形客户端。两轮使用银河种子 2026。服务端和两端 H1 均为生成器版本 2，地表种子 70435876，直径 200 米，364 块，初始 CRC `2d8891fe`。

| 用例与日志目录 | Server.log | Client1.log、Client2.log |
| --- | --- | --- |
| `Network.Collapse` · `NetDebug-G2-uf9udsu9/` | 对角柱 2、3 支撑屋顶 4。甲操作 3 拆柱 3，版本 5 只释放屋顶组 4。重发命中原回执，操作 4 的旧预览被拒。乙操作 3 在原角位 2 补柱被残件阻挡，版本仍为 5。乙操作 4 清组，版本 6 | 两端均检查单盒碰撞、模型和服务端刚体位置变化。客户端 2 记录 `debris blocked`。重建柱 5、屋顶 6 后两端均记录 `rebuilt OK`，版本 8、静态 4 件、动态 0 组，原姿态一致 |
| `Network.Footing` · `NetDebug-G2-hhhxs4ee/` | 挖掘 138 个采样，刷新 1 块。地基 1 接触掩码从 `0x1ff` 变为 `0x1e8`。建筑版本 5 一次移交地基 1、柱 3、墙 4，激活 1 个三盒刚体 | 两端均应用地形批次 1，核对每个成员的尺寸、相对姿态、碰撞、模型和组号。均收到服务端刚体运动，`NetworkFooting OK`，相邻地基 2 仍有九个支点 |

**G2 构建与回归**　Win64 Release 执行 `cmake -P build.cmake`，库测试 18/18，安装示例 9/9。GalaxyHaven 按第 7 节运行布局检查、`build tools` 和 `build editor`。另在 Development 下分别使用 `-Module=GalaxyHavenGameplay+GalaxyHavenServer` 和 `-Module=GalaxyHavenGameplay+GalaxyHavenClient`，两个目标的受影响模块均编译通过。联调使用编辑器专用服务端与独立 D3D11 客户端。没有完整链接或打包独立程序，未测跨平台、大规模残件、服务端帧耗时分布或同步字节数。

- `NetDebug-G2-4eh5y847` 的无界面服务端通过 `GameTools.Building`、`GameTools.Collapse` 和 `Server.HomeScene`。覆盖柱脚断开、过载重算、无效和重复操作不改状态、静态碰撞移交及清理前后的原位占用。`Chart.Structure` 静载回归见 `NetDebug-G2-v_ybqyg8`。
- `Network.PlacementInput` 的一服一端日志见 `NetDebug-G2-1wel5s3e`。B、1–6、R、左键放置与拆除通过，版本 2，无静态碰撞残留。拆除红框截图在 `Saved/Screenshots/WindowsEditor/NetworkDismantlePreview.png`。
- 一服双端分别在新空服复跑 `Network.Building`、`Network.Terrain`、`Network.Planet`，六份客户端日志均成功。三轮目录依次为 `NetDebug-G2-6ia2u_hb`、`NetDebug-G2-3_uv8ri3`、`NetDebug-G2-df9ylk69`。

**G3 三端证据**　GalaxyHaven 本机日志在 `Saved/Logs/NetDebug-G3-zf360iwb/`，查看 `Server.log`、`Client1.log` 和 `Client2.log`。种子 2026，H1 生成器版本 2、地表种子 70435876、直径 200 米、364 块，三端初始地形 CRC 均为 `2d8891fe`。复测时服务端设置 `-GHBuildPageSize=2`，三端加 `-GHTraceBuildSync`。下表的 CRC 只比较构件、归属、槽位、接触和断边等离散记录，UE 物理运动另行检查。

| 阶段 | 服务端裁决与两端观测 | 三端建筑 CRC |
| --- | --- | --- |
| 晚加入 · 版本 5 | 甲操作 5 拆柱 3 后再启动乙。乙分两页收到 4 条记录。地基 1、柱 2 和接头 2→1 保留，屋顶组 4 有一份动态模型和碰撞。确认后才降落 | `1ccf59dc` |
| 缺口恢复 · 版本 7 | 乙操作 1 清理组 4，服务端和甲到 6，乙的自动化测试故意跳过 6 的应用。甲操作 6 补柱 5，乙收到 6→7 时保留版本 5，请求恢复并分三页接收 5 条记录。重放旧增量 6，组件身份和版本不变 | `5ecadf67` |
| 恢复后再建 · 版本 8 | 乙操作 2 补顶 6。两端均记录 `NetworkLateJoin OK`。静态 ID 为 1、2、5、6，接头为 2→1、5→1、6→2、6→5，无活动残件或多余碰撞，甲恢复 0 次、乙 1 次 | `80b56529` |

**G3 构建与回归**　Win64 Release 的 `cmake -P build.cmake` 通过 18/18，安装示例 9/9。GalaxyHaven 布局检查 11/11，`build tools` 的 GameTools 18/18、游戏规则 4/4，`build editor` 成功。另在 Win64 Development 下分别用 `-Module=GalaxyHavenGameplay+GalaxyHavenServer` 和 `-Module=GalaxyHavenGameplay+GalaxyHavenClient` 编译受影响模块。使用编辑器专用服务端和两个独立 D3D11 客户端，未完整链接或打包独立程序。

- `NetDebug-G3-jkga1d4u` 下无界面服务端 5 项通过。其中 `BuildingPages` 在本地组装 2,049 条记录共 33 页，覆盖缺页、重复、跨页引用、历史窗口和快照后续更新。`BuildingReplica` 覆盖乱序、无效引用、断边、删除历史和拒绝时原状态不变。真实晚加入联调使用 4 条及 5 条记录，未测试大规模联机、大延迟、实际网络丢包、每帧耗时或同步字节数。
- 建造、拆柱、挖地基、地形和移动各在新空服跑一服双端。日志目录前缀为 `NetDebug-G3-`，后缀依次为 `dmqcs_d2`、`eusc29s_`、`vp1l2p7h`、`cedv0k16`、`o30bimhg`。两端均成功。键鼠 `PlacementInput` 和静载 `Chart.Structure` 通过，后缀分别为 `k9a3i_gm` 和 `7jeeu7kc`。
- 额外地形晚加入见 `NetDebug-G3-ig6xvwo8`。甲使用 `-TerrainFirst` 完成三次施工后才启动乙。乙降落前接收 580 个变更采样点并应用空建筑快照，服务端确认地形版本 3。乙继续施工后，两端均为 1,127 个变更采样点、CRC `53a1d595`、3 块落石。

**G4 实现**　B 进入建造，7 切墙，8 补墙。按下和释放左键定义同一视点的两条射线。预览和服务端分别投影到静态墙的局部中面，沿线段按 55 厘米半径选择格心。首次有效切割才把 336 × 260 厘米、厚 20 厘米的墙转换为 17 列 × 13 行单层格。V2 只提交实际增删，V3 按六面邻接分片。整笔修补要求新增区域接到原墙、没有玩家或物体占位、静载复核通过。

同墙静态片共享原墙 `WallId` 和 B1 槽位，每片有自己的结构 `Id`。分裂时落地片优先保留原编号，合并后多余编号标为已删。底行实心格接地基，顶部中心格接梁，断边随支点迁移。以剩余格数占比计算 560 千克整墙的分片质量，自重作用点取格心平均。静态盒与动态组合盒都按实心矩形合并，外露面生成模型。主动切掉的材料直接移除，已脱落片不参与修补。

**G4 三端证据**　GalaxyHaven 的 `Saved/Logs/NetDebug-G4-k9zwp14q/` 下保存 `Server.log`、`Client1.log` 和 `Client2.log`。银河种子 2026，三端初始地形均为 364 块、CRC `2d8891fe`。甲为玩家 256，乙为 257。三端逐版本比较含墙片编号与格表的建筑 CRC，运动另行检查。

| 阶段 | 服务端裁决和现场观测 | 三端建筑 CRC |
| --- | --- | --- |
| 建造 · 版本 1、2 | 甲建地基 1、墙 2。操作 3–7 分别伪造目标、使用旧版本、提交零向量、反向终点和超远视点，均被拒绝。原墙未转格，版本仍为 2 | `01867729`、`e39238c2` |
| 开洞 · 版本 3 | 甲操作 8 切掉 53 格。乙走到门内，操作 1 补墙被拒绝，版本和 168 个实心格不变。乙继续步行到地基上，双方观测墙局部 X 约为 −149 厘米 | `ac100141` |
| 封门 · 版本 4 | 乙操作 2 补回 53 格。持续往回走，双方均观测角色被挡在墙内侧，局部 X 约为 −45.85 厘米 | `c1209f45` |
| 横切 · 版本 5 | 甲操作 9 切掉 85 格，墙脚剩 68 格。上段 68 格进入组 3，质量 172.3 千克，只有一个活动刚体、一个碰撞盒和一份模型。两端观测到位移并记录 `NetworkWall OK` | `bb23b6cf` |

两端逐格射线核对版本 3、4、5 各 221 个位置的静态碰撞，并检查模型投影面积及上段移交后原位无重复静态盒。另两轮门洞验证见 `NetDebug-G4-0_8zvnze` 和 `NetDebug-G4-8rdjhwwy`。

**G4 构建与操作**　Win64 Release 的 `cmake -P build.cmake` 通过 18/18 并安装，独立示例工程通过 9/9，含两处切墙验证。游戏工程 `Tests/check_layout.py` 通过 11/11，`build tools` 通过 18 项库测试和 4 项游戏测试。`build editor` 成功，并按 G3 的模块参数在 UE 5.9 Win64 Development 下分别编译 Server 和 Client 目标受影响模块。联调使用编辑器专用服务端与独立 D3D11 客户端，未完整链接或打包独立程序。

单端输入测试 `GalaxyHaven.Network.DragWall` 见 `Saved/Logs/NetDebug-G4-kzisi0tf/`。在可见墙面按 7，同一帧内派发左键按下、移动和释放，切掉 53 格。按 8 沿原线拖动补回 53 格，最终版本 4，原墙编号不变。加 `-HomeScreenshots` 可生成 `Saved/Screenshots/WindowsEditor/NetworkWallDoor.png`。

**G4 回归**　日志目录前缀为 `Saved/Logs/NetDebug-G4-`。无界面服务端 7 项通过，见 `07btgw7u`，覆盖切割、修补、多片合并、质量、梁接头迁移、断边保留、非法快照和增量拒绝。静载 `Chart.Structure` 见 `91pj39w_`。一服双端建造、拆柱、挖地基、地形、移动各用新服，两端均通过，依次见 `55je8c9f`、`2zj98jys`、`4x3t46dk`、`kq12_dcn`、`jg9333o3`。G3 晚加入在改动前后均通过，见 `htqhp1fp`、`r2ne15_0`。更新后的摘要包含墙体字段，后一次版本 5、7、8 三端 CRC 分别为 `56bbd975`、`215f9055`、`a476f928`。一服一端 `PlacementInput` 检查 B、1–8、R、按钮、建造和拆除，见 `jzsc5vyw`。

**G5 操作与范围**　按 B、9 选择墙格，R 或模式按钮循环切换连铺、框填、框擦。单击一格，拖动后松开整笔提交。可从地基顶面向内 40 厘米的边缘起墙，也可从静态墙接着铺。原墙为 17×13 格，向左、向右、向上各留 8 格，施工面为 33×21 格，厚一格。每笔锁定同一地基边，暂不绕角、跨地基或编辑动态组。底行中间 19 格可直接接地基，原墙顶部中心格接梁，质量按原墙 221 格折算。7、8 保留扫掠切补，8 限原墙范围。

**G5 规则与同步**　`GHWall` 将端点量化到格。连铺逐面走格，经过角点时固定先跨列，反向拖动覆盖相同格。矩形含两端。V2 批量提交后由 V3 重标，按原墙 ID 归并静态片段。已移交或已清理的顶片仍用于追踪梁断边，原槽新墙不会继承该断边。服务端复算射线、距离、实际新增区域的占位和承重，整笔只更新一个版本。

每片按行分为 5×3 个 8×8 块。每个变化块传块号和 64 位最终实心掩码，清空也发零值。首次编辑整墙以原有 221 格为基线。快照和新片从空白恢复，仅发送非空块。只转组时可以不发材料块。格表和片段编号、原墙编号、动态组号、删除标记共同参与 CRC。残件从已确认的建筑记录取墙格，避免经刚体通道再传整表。沿用 G3 的分页、32 笔历史和缺失增量恢复。分块用于传输，局部连通片和受影响结构仍完整复核。

**G5 晚加入穿门**　2026-12-18，UE 5.9 Win64 Development，种子 2026，编辑器专用服务端和两个独立 D3D11 客户端。日志目录为游戏工程的 `Saved/Logs/NetDebug-G5-77mz9bv7/`，包含 `Server.log`、`Client1.log`、`Client2.log`。按第 7 节执行 `Network.GridBuild`，甲先建地基 1 和墙 2，乙在版本 6 才连接。甲逐版本检查 693 个位置的材料、实际静态碰撞和模型投影面积，乙从版本 6 做同样检查。

| 版本 | 服务端裁决和客户端观测 | 变化块数 | 建筑 CRC |
| --- | --- | --- | --- |
| 3 | 甲操作 3，连铺 13 格，墙共 234 格 | 2 | `19c02fef` |
| 4 | 框填 33 格，横跨第 15/16 行及列，共 267 格 | 4 | `94647a51` |
| 5 | 框擦 22 格，保留 24 个延伸格，共 245 格 | 4 | `1d3c005a` |
| 6 | 开门洞移除 53 格。乙从两页快照恢复 192 格。乙站在洞内，操作 1 框填返回占位，现场和版本均不变 | 4 | `ebcf7d50` |
| 7 | 乙实际穿过，局部 X 约 −149 厘米，操作 2 填回 53 格。回走被挡在约 −46 厘米处，共 245 格 | 4 | `d4f757ee` |

版本 3 至 5 对照甲和服务端，版本 6、7 三端逐版本一致。两端均记录 `NetworkGridBuild OK`。另一轮见 `NetDebug-G5-ru5w4_tu`。

**G5 输入与恢复回归**　下列目录均以游戏工程的 `Saved/Logs/NetDebug-G5-` 为前缀。键鼠 `DragWall` 见 `_ky53h3o`，快拖切补各 53 格，点建 1 格、连铺新增 4 格、框填新增 6 格、框擦 11 格，最终版本 8。可用 `-HomeScreenshots` 记录 `NetworkWallGrid.png`。`PlacementInput` 见 `tymjtvdt`，含墙格按钮和 R 循环。`Chart.Structure` 静载见 `_3467win`。G4 双端 `Wall` 改动前后见 `juel0u8x`、`h0c9we0y`。格表扩展后版本 3、4、5 三端 CRC 依次为 `c3a103a1`、`7db5d782`、`7fb36a1a`，末次横切仍为 68 格静态、85 格删除、68 格归入组 3。G3 双端 `LateJoin` 改动前后见 `5yow3g64`、`h7r6y1z7`。乙漏掉版本 6，从版本 7 快照追平后忽略旧包，最终版本 8 三端 CRC 均为 `a476f928`。

**B1 修复复验**　原先先算三维距离再比较，开方和中间运算的舍入可能改变边界与平局。改为优先比较平方距离，接近边界或数值超出安全计算范围时按原始坐标精算。1,626 组精确球面样本中，失败从 249 组降为 0 组。分项统计中，球面误拒 132 次、等距选错 117 次、半径外误接纳 117 次均归零，三项有重叠。另用 [Python 任意精度整数](tests/verification/checks/generate_distance.py)生成 7,083 组样本，[双序验证](tests/verification/checks/distance.cpp)共 14,166 次，结果一致。

**B1 用例隔离**　每个非法输入用例从已确认可放置的快照开始，只改变待测项。半径、瞄准点和候选坐标分别检查，两个三维点逐轴覆盖正负无穷和 NaN。在独立副本分别删除这三项校验，测试依次失败 5、9、9 次。另去掉非零瞄准点的一个交叉项，双序等距用例也能检出。

**构建与示例**　12 种 Release 组合包括全量、五个单模块、仅背包与数学、仅建造与结构破坏、仅结构破坏与体素，以及分别关闭建造、结构破坏或体素。连同建造单模块 Debug，核对 13 份安装清单共 87 条 SHA-256。全量安装的放置、搭桥和切墙示例各连续通过 10 次。仅建造安装包的独立对照和计时 3/3 通过。MSVC 的安装示例与仓库内测试统一使用 UTF-8，已检查两份切墙程序的中文错误信息。

**T2 补充证据**　全量和仅启用两个依赖时，分别运行仓库内的 `aggregate.cut_wall` 和安装包的 `cut_wall`。缺少任一依赖时核对两处都未注册。双模块安装示例用 `ctest -R "^cut_wall$" --repeat until-fail:10` 连续通过 10 次。固定场景同时覆盖原点和平移一个块长的位置，核对冲突与数据不全时原场景不变、重复补洞保留 ID、移交后不重复脱落，以及静态材料最终刷新范围。

**G5 双端施工与支撑**　见 `Saved/Logs/NetDebug-G5-13nhs09v/`，新空服复跑见 `Saved/Logs/NetDebug-G5-0skcdbn6/`。两端运行 `Network.GridSupport`，角色 256 为甲，257 为乙。甲放地基，乙从空边起第一列，双方都开始测试后才有第二笔墙体操作。两轮两端均输出 `NetworkGridSupport OK`。比对三端 `building state` 日志，版本 1 至 47 无缺失且每个版本的 CRC 一致。

| 版本 | 双端核对结果 |
| --- | --- |
| 3、38 | 纵横两笔铺成 35 格倒 L 形墙，擦到只剩起点后再点建 34 次。两端分别对比这两个版本的格表，693 个位置完全相同。建筑 CRC 包含版本号，跨版本直接比较格表 |
| 39 至 41 | 甲放角柱 3。乙操作 36 从格 (24,14) 铺到 (25,15)，仅中间格 (25,14) 碰到柱顶。服务端返回占位，版本仍为 39，墙形未变。拆柱后重试新增 3 格 |
| 44 | 先补右柱再擦左柱 (7,7)，片段 2、4 均静止且有碰撞，各保留 7、43 格。服务端未生成残件组，CRC 为 `d353136f` |
| 45 至 47 | 修补左柱后合并为 51 格，移除右柱后恢复最初 35 格。再擦同一格，片段 2 保留 7 格，片段 5 的 27 格全部移交动态组 5。服务端只生成一组，CRC 为 `7ed3aa1f` |

**G5 服务端测试**　`Saved/Logs/NetDebug-G5-log27cdx/Server.log` 中 10 项通过。`GridSupport` 独立从空地基逐格建 35 次，与两笔拖建逐格对照。`WallSupport` 验证移交、清理顶片后补墙均不会自动恢复断边。`GridReplica` 验证首改、跨块、漏块、乱序、重复、越界位、归属错误、清空块和只转组。`HomeScene` 验证俯视沿边连铺、向上起墙及只挡中央一格时 15 格框填整笔拒绝，原材料、版本、编号和碰撞组件不变。解除阻挡后原请求一次生效，再框擦恢复底行。

**G5 本机测量**　在上述无界面服务端运行 `GalaxyHaven.Server.HomeScene` 时加 `-GHProfileGrid`。Intel Core Ultra 9 285K，MSVC 14.44.35207 工具链，UE 5.9 Win64 Development。已有底行 5 格，沿其上方预览 5×3 格框填，横跨两个块。预热 32 次、取样 501 次，单次中位数 30.50 µs、P95 为 32.40 µs。包含射线、占位、编辑、连通片和静载试算。未计提交、绘制、网络传输或整帧耗时。未测分配次数、大规模结构、残件并发或实际传输字节数。

**G5 联机回归**　建造、拆柱、挖地基、地形编辑与角色移动分别启用新空服，五轮的两名客户端均通过。对应日志目录后缀依次为 `ri3d25_r`、`ptbuge5q`、`eu3k7_0_`、`1hl_rhbl`、`9zqnnshl`。地形编辑后两端均记录 1,127 个采样点、CRC `53a1d595` 和 3 块落石。

**G5 构建范围**　GameTools Win64 Release 执行 `cmake -P build.cmake`，18/18 通过并安装。独立示例工程 `build/g5-examples` 使用安装包，9/9 通过。GalaxyHaven 的 `Tests/check_layout.py` 通过 11 项，`build tools` 通过 18 项库测试和 4 项游戏测试。`build editor` 及使用 G1 所列 `-Module` 参数的 Server、Client 受影响模块均构建成功。未完整链接或打包独立程序，未测其他平台。仍使用本机平级 GameTools 工作树，未改动 `dependencies.yaml`。锁定的 `39fb269` 缺少所需规则，更新依赖前须确认相应提交已推送。

**G6 操作与边界**　按 B、0 或点“爆破”。橙色球和中心点预览实际命中位置与范围，左键单击引爆。预览无碰撞。按住左键换工具会取消未完成的原点击。服务端只接受命中静态建筑的射线，沿用 G1 的身份、操作号、距离、遮挡、版本和重放检查，重新计算爆心，不接收客户端指定的半径、冲量或破坏结果。爆破不消耗库存，不破坏地基、地形、角色或动态组。

`GHWallEdit.cpp` 的 `PlanBlast` 根据构件记录选取受影响的墙，按原墙 ID 排序合并，避免多盒重复结算。球内和球面上的墙格按三维格心判定，柱、梁、屋顶按构件中心移除。V2 批量清格，V3 重新分片，复用 G5 的片段编号和断边迁移，再由 `ResolveSupports` 在受影响地基上统一求解。成功只发一个版本，空操作或中途失败不提交。新增动态组按爆心至组质心的方向施加推力。

**G6 撞击**　静态碰撞盒只在服务端监听真实刚体接触。按受击构件的质量乘以配置速度得到冲量阈值。低于阈值不入队，等于阈值可入队，同一目标取最大单次冲量。队列属于当次家园场景，按目标先入先出。下一次 `TG_PrePhysics` 按预算取一批，复核构件 ID、主碰撞盒和静态归属，丢弃已换形、拆除或掉落的旧目标。普通构件断开下方支撑，地基撤销接地标记。整批只求解和提交一次，对各新组汇总受击冲量并限幅，不在碰撞回调里递归拆件。

服务端配置位于 `Config/DefaultGame.ini` 的 `[/Script/GalaxyHavenGameplay.GHGalaxyGameState]`。半径随星图发送给客户端。

| 参数 | 默认值 | 单位和用途 |
| --- | ---: | --- |
| `BlastRadiusCm` | 110 | 球形半径，厘米 |
| `BlastSpeed` | 40 | 新脱落组的径向速度增量，厘米/秒 |
| `ImpactSpeed` | 900 | 残件撞击普通构件的等效速度阈值，厘米/秒 |
| `RockImpactSpeed`、`FoundationImpactSpeed` | 350、650 | 保留原有落石撞击普通构件和地基受击的阈值，厘米/秒 |
| `MaxImpulseSpeed` | 900 | 对新组施加的总冲量上限除以质量，厘米/秒 |
| `ImpactTargetsPerStep` | 8 | 每步最多处理的受击目标数，至少 1 个，其余保留到后续物理步 |

**G6 规则验证**　2026-12-18，Win64 UE 5.9 Development。以下日志目录后缀相对于 GalaxyHaven 的 `Saved/Logs/NetDebug-G6-`。无界面专用服务端 `k59jw_y7` 共 12 项通过。`GameTools.Blast` 覆盖旋转墙角同时切两墙并拆柱、三维闭球边界、多片合并、历史断边、重复编辑、非法输入和分片编号耗尽时整批回滚。`GameTools.Impact` 覆盖阈值两侧和相等、非有限值、多次接触取最大、四目标每步取两个、跨步失效、重建换盒与多处支撑同时失稳。多人联调使用新空服、种子 2026 和独立 D3D11 客户端，复跑方式见第 7 节。

**G6 多盒爆破**　`Network.Blast` 见 `pt9szo2p`。甲放地基和墙，乙擦除一格，墙体被拆为多个碰撞盒。甲操作 3 伪造偏移 50 厘米的爆心，服务端拒绝。操作 4 的真实爆破一次生效，同号重发只返回原回执。操作 5 使用过期版本被拒绝。操作 6 重新瞄准后成功。两端逐格检查 693 个位置的静态碰撞、材料分布与模型投影面积，拒绝和重发不替换组件。

| 版本 | 现场结果 | 三端建筑 CRC |
| --- | --- | --- |
| 3 | 单格开孔后剩 220 格，第一次爆破范围涉及 4 个盒 | `4b68aafa` |
| 4 | 一次提交只改 1 个构件，剩 126 格。第二次爆破范围涉及 5 个盒 | `547a8dec` |
| 5 | 再次只改 1 个构件，剩 85 格 | `6c084e41` |

**G6 撞击对照**　甲创建地基 1，乙在 3 号边竖起 8 格短墙 2，甲在 2 号边建成 106 格带悬挑的墙 3。对准第 5 行引爆，移除底部 11 格。两轮都先达到版本 5，三端 CRC 为 `bd43e4ab`。95 格上段移交组 3，质量约 240.7 千克，带三个组合盒。两轮只改变服务端受击阈值，均使用真实刚体接触，未注入命中或冲量。

| 双端用例及日志后缀 | 服务端记录，冲量单位为千克·厘米/秒 | 稳定结果 |
| --- | --- | --- |
| `Network.Impact` · `uyldx4u7` | 爆破给组 3 施加 9,629.0。约 0.57 秒后撞击墙 2，冲量 159,771.9 高于阈值 18,244.3。断开接头 2→1 后，给组 2 的冲量限幅至 18,244.3 | 版本 6，两个活动组，各有唯一模型和组合碰撞。三端 CRC `c5e0e19b` |
| `Network.WeakHit` · `8_cbthe2` | 同一对构件真实接触，冲量 159,627.2 低于提高后的阈值 2,027,149.3，未入队 | 版本 5，墙 2 仍接地基，仅有组 3。三端 CRC `bd43e4ab` |

**G6 输入与兼容性**　`PlacementInput` 见 `o_8lxelx`。按住鼠标切换爆破再松开，原地基和回执不变，随后正常拆除。`DragWall` 见 `4tthlfw6`。完成版本 8 的铺设和擦除后，按 0 确认预览球心、半径、无碰撞和未提交，单击后版本 9，实际墙心碰撞消失。现场截图为 `Saved/Screenshots/WindowsEditor/NetworkBlastPreview.png`、`NetworkBlastResult.png`。

改动前的 `GridSupport`、`GridBuild`、`Wall` 基线见 `4qeh5kdz`、`70xgelrs`、`bg37uh97`。开发时残件阈值试用 550 厘米/秒，G4、G5 的原墙脚会在首次移交后又被砸落，原用例等待结束时没有复查。现将残件与落石分开配置，残件阈值采用 900 厘米/秒，原用例持续检查最后两秒的版本。最终 `Wall` 见 `t6to4v3j`，冲量 100,719.6 低于 155,076.9，版本停在 5。`GridSupport` 见 `dhqngc5s`，冲量 11,542.9 低于 15,963.8，版本停在 47。两轮三端逐版本摘要一致。

**G6 回归**　其余日志后缀为 `Chart.Structure` 静载 `hrqgvjga`、`Building` 建造 `kurgelvp`、`Collapse` 拆柱 `jfvljhx7`、`Footing` 挖地基 `oir7dn6n`、`Terrain` 地形 `fhpdmu26`、`Planet` 移动 `4iwnrt02`、`GridBuild` 晚加入穿门 `888temh1`、`LateJoin` 丢失增量恢复 `6x3min2t`。最后一轮乙漏掉版本 6，从快照恢复到 7 并忽略旧包。最终共 16 个独立测试会话，其中 12 轮一服双端、2 轮一服一端，另有无界面服务端和静载各一轮。共 39 条自动化成功记录，未发现测试失败或引擎错误。

**G6 构建与限制**　GameTools Win64 Release 运行 `cmake -P build.cmake` 通过 18 项测试并安装，`build/g6-examples` 使用安装包构建，9 项示例通过。GalaxyHaven 的布局检查通过 11 项，`build tools` 通过 18 项库测试和 4 项游戏测试。`build editor` 成功，按 G1 的 `-Module` 参数分别验证了 Server 和 Client 目标的 Gameplay 及对应专属模块。使用本机平级 GameTools 工作树，未更新 `dependencies.yaml` 的旧锁定版本。未完整链接或打包独立程序，未测其他平台。已用确定性测试核对队列处理上限，未测大规模同时撞击、帧耗时分布、分配次数或网络字节数。

**G7 操作与边界**　按 B、T，依次点击地基与另一构件或残件。黄色虚线预览第二个点，青色挂点和绳表示已确认，切换工具仍显示。按 R 开始收绳，再按一次保持当前绳长。按 X 取消首点或解除整根绳。每人一根绳，选点时角色距目标不超过 12 米，两点连接时跨度不超过 18 米。不能连接自身或同一刚体内的两件构件。绳索只在两点间传力，显示网格无碰撞，未模拟绕障或缠绕。

**G7 服务端与同步**　挂点走 G1 的操作号、回执、身份、版本、视线和距离检查。服务端重新射线命中，按构件局部坐标存点。组合刚体按成员相对姿态定位。墙面另存原墙 ID 和格号。角色复制挂点、收绳状态和绞盘序号，切换收绳与解除只核对本人的当前绞盘，避免其他人施工时无法解除。绑定、暂停、释放不增加建筑版本。

每次提交建筑变化时，先追踪旧成员和同一格材料，再允许跟随本次新移交的片段。旧动态组不接收后来补回的格子。两点合成同一个刚体、格子或构件消失、残件清理、角色失去控制或销毁时释放整根绳。客户端仅在编号、格子和组归属相符时显示挂点，避免建筑增量和角色状态抵达次序不同而暂时拉到空格。

**G7 牵引与超载**　在服务端物理步前求解单向弹簧距离约束。松弛时无推力，绷紧时按伸长量和挂点分离速度计算拉力，在真实挂点施力。两端可移动时采用约化质量。两端固定时采用 260 千克等效质量。默认 `WinchSpeed=220` 厘米/秒，收绳下限 30 厘米，`WinchMaxForce=1600000` 千克·厘米/秒²，轻片相对加速度上限 2,800 厘米/秒²。

固定端以拉力乘 0.4 秒折算接头载荷，与 G6 的质量乘速度阈值比较。碰撞和超载共用每步 8 个目标的默认预算，同件只结算一次。牵引仅提交断边，释放时不附加碰撞冲量。已换碰撞盒的旧撞击不挤占新牵引的预算，超预算的拉力按下一步现场重算，解绑后不会留下待执行的拉力。

**G7 分片与离线验证**　以下日志位于游戏工程 `Saved/Logs/NetDebug-G7-<后缀>/`。种子 2026，每轮新空服，三端加 `-GHTraceBuildSync`。服务端自动化见 `j49qphko`，13 项通过。新增 `GameTools.Winch` 覆盖局部坐标、非法输入不改状态、合片、清空、重复切补、旧组不接回、绳松弛与限力。

| 用例及日志后缀 | 服务端与两端结果 |
| --- | --- |
| `Network.WinchAnchor` · `wtapi0lc` | 乙的挂点随格 252 从墙 2 移交到片 3。擦除自动释放，修补后未复挂。伪造位置和旧序号请求被拒，同号重发只回放。最终版本 5，绞盘序号 7，三端 CRC `422fa50c` |
| `Network.WinchLogout` · `aowtb02v` | 乙挂好两点，甲确认可见后直接关闭乙进程。服务端记录 `reason=unpossessed`，序号 3 双点归零。甲只剩自己，绳与挂点消失，版本 2，CRC `e39238c2` |
| `PlacementInput` · `g6pq4k7h`，`DragWall` · `zirsjltg` | 分别使用一服一端。无挂点时收绳与解除不可用。爆破后按 T 选择两点，检查无碰撞与切换工具后仍可见，按 X 解除。版本保持 9。截图见 `Saved/Screenshots/WindowsEditor/NetworkWinchBound.png` |

**G7 拖墙与重建**　`Network.Tow` 使用六个独立的种子 2026 空服重复验收。日志后缀为 `hy39dhmu`、`r21a1drb`、`_y13k2nq`、`e5k73_zl`、`rezk77uq`、`fpa2x59x`。第五轮给两个客户端加 `-GHTowSwap` 互换分工，末轮使用默认分工。每轮只产生一次墙 2 超载，三端版本 1 至 5 的离散状态一致。下表以第一轮为例。

| 建筑版本 | 操作与服务端裁决 | 三端 CRC |
| --- | --- | --- |
| 1、2 | 甲操作 1、2 建地基 1、墙 2。乙操作 1 至 3 挂地基、挂墙并收绳，建筑仍为版本 2 | `01867729`、`e0f9c2f8` |
| 3 | 拉力折算载荷 527,028.4 超过阈值 504,000。断开 2→1，创建 560 千克的组 2。主盒撤下，组合碰撞和物理模拟就绪，附加冲量为 0。乙的绞盘序号 4，挂点随组 2 移动 | `f562b34a` |
| 4 | 甲操作 3 在原槽建墙 3，此时组 2 仍活动。两端记录的最大位移为 318.9、317.7 厘米。乙操作 4 至 8 暂停、解除、重挂动态组和地基、再次收绳，序号到 9，新墙接头完好 | `09be97eb` |
| 5 | 甲操作 4 清理旧组 2。服务端记录 `reason=lost anchor`，序号 10。两端确认无残件、无挂点，地基和新墙的模型、碰撞、接头均保留 | `4b884ed9` |

开发时发现联机测试的时序和选点问题。甲清理过快会使乙跳过中间状态检查，现由乙确认重挂并再次收绳，甲观察到该次收绳才清理。翻倒的残墙还可能在请求往返时挡住远侧瞄准点，服务端正确拒绝该请求。重建用例改从近侧地基角落旋转两次选回原槽，并要求槽位持续可建 0.5 秒。交换站位时，重新挂地基也可能斜穿残墙，因此两名玩家各选靠近自己的外角。保留服务端视线与占位检查。

**G7 回归**　改动前的 `Blast`、`Impact`、`WeakHit` 基线见 `dt61wosg`、`m_av63pa`、`j_oys1hm`。改动后三轮分别见 `pysai22t`、`wxvsgv0s`、`inji782a`。默认撞击冲量 159,878.1 高于阈值 18,244.3，版本 6 有两个活动组。高阈值对照中冲量 159,408.4 低于 2,027,149.3，版本 5 只有一个活动组。

其余回归为 `Chart.Structure` · `8ggrrp2y`、`Building` · `semb3m8m`、`Collapse` · `7_ygczmp`、`Footing` · `y1yv4ia8`、`Terrain` · `f5jld9dk`、`Planet` · `_gkg_zvg`、`Wall` · `lh0si9tx`、`GridSupport` · `2quvdwhp`、`GridBuild` · `ret4l2qt`、`LateJoin` · `p1050sxt`。跨块支撑验证了全部 47 个版本，丢包恢复时乙恢复到 7 并忽略迟到的 6。

**G7 构建与限制**　Win64 Release 执行 `cmake -P build.cmake` 通过 18 项测试并安装，`build/g7-examples` 的安装包示例通过 9 项。GalaxyHaven 布局检查 11 项、工具构建 18+4 项、Editor 构建及 Win64 Development Client、Server 的 Gameplay 和各自专属模块均通过。上述最终验收共 24 个独立会话，含 20 轮一服双端、2 轮一服一端、1 轮无界面服务端和 1 轮静载，共 56 条自动化成功记录。使用平级 GameTools 工作树，未改依赖锁。UE 联调使用编辑器专用服务端与独立图形客户端。未完整链接、打包独立程序或验证其他平台。未测多绞盘并发、帧耗时分布、分配次数或同步流量。

**T2 穷举对照**　在原点对 15 格墙的 32,768 种切除子集分别跑单锚和双锚。共 65,536 组通过，60,150 组产生脱落，54,618 组挂件脱落。逐格遍历与片段支撑图的静态成员、删除格和脱落组一致，每个初始成员恰好归入一个集合。[切墙示例](examples/cut_wall.cpp)用 `--exhaustive` 运行穷举，常规 CTest 只跑固定场景。

**T2 本机测量**　Intel Core Ultra 9 285K，MSVC 19.38.33145，Win64 Release。15 格单锚墙清除中列 3 格，得到两片各 6 格，连挂件共 3 个节点、1 条接头。[计时程序](tests/verification/benchmarks/t2.cpp) 计时批量编辑、标记、栈上建图和支撑求解。单线程预热 32 轮、计时 501 轮，中位数 0.8 µs、P95 0.8 µs，另测一次普通 `operator new` 共 25 次，其中临时分配 18 次。未计入示例的集合构造、逐格对照、残件移交、结果销毁和引擎开销。

**V3 补充证据**　以局部曼哈顿距离建立邻接关系，用 Warshall 传递闭包独立计算归属。穷举 5 种区域形状的 110,592 种占据组合，分别在零点、跨原点、最小坐标和末格位于最大坐标的区域验证，442,368 次调用的逐格标签、各片格数和输入状态全部一致。共用区域校验后也复跑了 V2 的 151,648 次对照，全部通过。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖 4,096 格的实心、细颈、切断、棋盘格和全空五种形状。可复跑[独立对照](tests/verification/checks/v3.cpp)和[计时程序](tests/verification/benchmarks/v3.cpp)。

**V2 补充证据**　独立参考程序扫描完整区域，按六个相邻单元计算刷新块。共 37,912 组输入，含成功 23,332 组、越界 864 组和冲突 13,716 组。正逆序各跑预览和提交，共 151,648 次调用，差量、块集合和输入状态均符合预期。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖跨 8 块的填充、重放、冲突、预览清除和实际清除。可复跑[独立对照](tests/verification/checks/v2.cpp)和[计时程序](tests/verification/benchmarks/v2.cpp)。

**V1 补充证据**　用 Python 任意精度整数计算参考结果，4,289 条对照全部通过，其中拆分 739 条、还原 1,213 条、刷新范围 1,574 条、线性索引 446 条、逆向索引 317 条。[本机性能记录](modules/voxel/README.md#本机测量) 覆盖单格换算及 4,096 格的两种刷新场景。可复跑[独立对照](tests/verification/checks/v1.cpp)和[计时程序](tests/verification/benchmarks/v1.cpp)。

**T1 补充证据**　全量和仅启用两个依赖的构建都注册了 `aggregate.build_bridge` 与安装包的 `build_bridge`。只启用建造、只启用结构破坏、两者都关闭时，均确认联合测试未注册，其他可用测试通过。双模块安装示例用 `ctest -R "^build_bridge$" --repeat until-fail:10` 连续通过 10 次。本次只增加示例和测试，未改 B1、D1 算法或公开接口。

**D1 补充证据**　按 Warshall 传递闭包穷举 0 至 4 个节点的 11,895 种简单图状态与固定点组合，连同节点排列、边方向和重复断边共对照 281,259 次，结果全部一致。[本机性能记录](modules/destruction/README.md#本机测量) 覆盖单边断开和大组脱落。可复跑[独立对照](tests/verification/checks/d1.cpp)和[计时程序](tests/verification/benchmarks/d1.cpp)。

**B1 补充证据**　用整数平方距离和有序容器作独立对照，覆盖 73,728 种位置、朝向、半径、接触、锚定与冲突组合。置换候选、接头和占位顺序后共对照 147,456 次，结果全部一致。[本机性能记录](modules/building/README.md#本机测量) 覆盖放置成功、单槽冲突及 64 个同朝向候选同时等距。可复跑[独立对照](tests/verification/checks/b1.cpp)和[计时程序](tests/verification/benchmarks/b1.cpp)。
