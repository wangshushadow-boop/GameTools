# GalaxyHaven 独立调试窗口与运行时调参服务

> 临时设计与多 Agent 实施任务书 · 2026-12-19 · **P0–P5 已接入，开发环境主流程通过**。开发主要在平级的 [GalaxyHaven](../GalaxyHaven/README.md) 完成。交付进度、覆盖边界和未验证项见第 9 节。

**立即试用**　Windows 双击 [启动调参联调.bat](../GalaxyHaven/启动调参联调.bat)。用 F10 唤回调试窗。完整命令见 [游戏 README](../GalaxyHaven/README.md#独立调试窗口)，分域参数见[参数清单](../GalaxyHaven/Tests/debug_parameter_catalog.json)。

**要达到的体验**　启动一服双端，桌面出现两个游戏窗口和一个独立调试窗口。把调试窗口移到副屏，在主屏跑动、战斗或建造。调大甲的视野只影响甲，调整全服跑速时两端和专服采用相同规则。可以随时看实际速度、把两套参数来回切换、撤销改动和导出满意的方案。关闭工具后游戏继续运行。

## 1. 直接交给 Codex 的执行指令

复制下面整段到有权访问两个仓库的 Codex 会话。若只做某个阶段，在末尾写明范围。

~~~text
请执行 GameTools/PLAN-debug-tools.md，实际编写代码、集成、运行测试并回填第 9 节。
你是主 Agent。先读两个仓库的 AGENTS.md、README、目标模块说明和当前代码，查看两边 git status 和已有改动。
从第 9 节首个未完成阶段续做。先完成 P0 共享契约，再调用多个子 Agent，按第 7 节分批并行派工。
你负责共享文件、集成、构建、启动专服和双端、审核子 Agent 结果。不得覆盖已有工作或重置工作树。
优先交付能真正打开的独立桌面窗口，跑通本地 FOV、联机建造吸附、下一招伤害，再接入其余领域。
没有另行限定时连续推进 P0 至 P5，不在设计、脚手架或首批样例处停下。可选 Web 入口默认关闭。
遇到失败先复现、修复并重测，独立任务继续推进。不能验证的内容记录原因、复现方式和接续点。
遵守专用服权威与模块边界。保留 docs 历史，不改引擎，不自动提交或推送。
交付时报告新窗口启动命令、覆盖清单、两仓库改动、测试结果、性能数据、日志位置与未验证项。
~~~

## 2. 独立窗口是首版主入口

### 启动与焦点

- 在 [启动脚本](../GalaxyHaven/Scripts/workspace.py) 的 `run multiplayer` 增加 `--debug-window`，另提供 `启动调参联调.bat`。沿用本机回环专服和两个独立游戏进程。只让 Client1 就绪后自动打开调试窗口。Client2 可按 F10 打开自己的窗口，默认仅能调整本机表现、查看获准公开的数据。普通联调与自动化不自动弹窗。
- 在 Client 的 `Private/Debug/GHDebugWindowSubsystem.*` 中参照 [GHInventoryPanel](../GalaxyHaven/Source/GalaxyHavenClient/Private/Inventory/GHInventoryPanel.cpp) 管理本地玩家生命周期。用 `FSlateApplication::AddWindow` 和顶层非模态 `SWindow` 承载 `SGHDebugPanel`。现有 Client 已依赖 Slate 和 SlateCore。窗口独立于游戏视口，支持拖到副屏、缩放、最小化、可选置顶。专服和无图形环境不创建窗口。
- 每个本地玩家最多一扇。初次自动打开不抢焦点，可用 `FocusWhenFirstShown(false)` 与 `EWindowActivationPolicy::Never` 控制首次显示，并实测点击可编辑。F10 手动打开、还原或唤回已有窗口。仅在当前游戏窗口或所属工具窗口激活时处理一次按下，忽略长按重复。用限定窗口的 Slate 输入预处理器，覆盖地表、星图、背包和营地，避免只在地表绑键。快捷键可重绑。
- 切到工具时复用 [SGHPlanetView](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/SGHPlanetView.cpp) 的 `OnFocusLost/ClearWalkInput`。释放鼠标捕获和锁定，清空行走、瞄准、蓄力、连放、工具和拖拽意图。按现有路径通知专服取消，切回后须重新按下。工具输入不能穿透到攻击、施工或聊天。切窗不会暂停世界。需要边移动边调值时，支持在游戏获得焦点时用可配置快捷键微调收藏项、切换 A/B。
- 按实例保存窗口位置、尺寸、收藏和筛选。首次优先放副屏，否则靠工作区边缘，屏幕移除、分辨率或 DPI 改变后保证标题栏可达。关闭只停止订阅和采样，保留本局已提交调整。用弱引用、关闭回调和 `Deinitialize` 释放窗口、输入处理器与委托。控制器更换或断线时清空目标、草稿和旧回执，重连后重新获取权限与快照。

### 窗口内容

~~~text
GalaxyHaven 调试   Client1 · 玩家甲   专服 127.0.0.1   可修改   [选择目标 ▾]
┌──────────┬──────────────────────────────────────────┬─────────────────┐
│ 收藏     │ 搜索名称、键或说明      [仅看已改]      │ 实测 · 玩家甲   │
│ 最近修改 │ 移动          当前值    基线    生效时点 │ 速度 687 cm/s   │
│ 移动     │ 快跑速度  ━━━●━━  760    700    下步  ↺  │ 状态 快跑       │
│ 相机     │ 跳跃初速  ━━●━━━  460    460    下跳  ↺  │ 版本 移动 12    │
│ 动作战斗 │ 建造          编辑值    生效值           │ 最近回执 已应用 │
│ 建造地形 │ 吸附进入       14 cm     10 cm     待提交│ 帧率 / 延迟曲线 │
│ 更多…    │ 吸附退出       20 cm     15 cm     待提交│ 变更记录        │
└──────────┴──────────────────────────────────────────┴─────────────────┘
 [应用本组] [放弃草稿] [撤销] [重做] [恢复]    [A ⇄ B] [导入] [导出]
~~~

顶栏始终显示当前实例、目标、权限和连接状态。参数、指令、监控分页。每行可查看说明、单位、来源、推荐范围、硬约束、实际生效值及拒绝原因。数值用滑块配精确输入，布尔值用开关，枚举用选择框，向量和颜色用分量编辑，曲线和数组支持增删、排序、预览和整组校验。高风险操作显示影响对象、数量与恢复限制，再确认执行。

## 3. 现有基础与模块职责

| 位置 | 当前可复用内容 | 实施要求 |
| --- | --- | --- |
| [GameTools](README.md) | [动作](modules/action/README.md)、[战斗](modules/combat/README.md)、[建造](modules/building/README.md) 等只接收普通数据，[战斗回放](examples/README.md#战斗调参和回放)已有快照样例 | 默认不改库。游戏配置、调试 UI、UE 类型、网络、文件和权限留在游戏。确有跨项目复用算法时独立提取 C++20 模块并补齐构建、安装与测试 |
| GalaxyHavenGameplay | [控制器](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHInventoryGameMode.cpp) 创建 Journey、BuildingSync 等组件，[Journey](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) 已有请求和本人回执 | 新增 `Public/Debug/`、`Private/Debug/`。定义共享类型、分域快照、世界级查询和变更通知。在有主连接的控制器上挂 `UGHDebugComponent` 承载 RPC |
| GalaxyHavenServer | [服务端模块](../GalaxyHaven/Source/GalaxyHavenServer/Private/GalaxyHavenServerModule.cpp) 已有裁决委托 | `Private/Debug/` 负责授权、校验、变更提交、审计和命令。启动时绑定 Gameplay 声明的委托，退出时解绑。每个世界独立持有会话状态 |
| GalaxyHavenClient | 地表已有 `gh.Build.*` 控制台变量，星图、背包已使用 Slate | `Private/Debug/` 负责窗口、控件、本地参数、预设、图表和可视化。工具只提交意图。客户端和专服分别依赖 Gameplay，Gameplay 不反向引用专属模块 |

**必须隔离星图和热更新。** [GHGalaxyGameState.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Galaxy/GHGalaxyGameState.cpp) 的 `OnRep_Chart` 会重建地形数据、重置客户端建筑版本并打开家园。保留初始 `Chart.Placement` 作为基线，调参用独立复制字段和独立通知。禁止调用 `PublishChart` 或重发整个 Chart 来刷新参数。

## 4. 参数与热更新契约

### 4.1 一份定义，多处使用

按领域注册，提供 `RegisterDomain`、`ReadSnapshot`、`ValidateBatch`、`ApplyBatch`、`Subscribe` 五类操作。窗口、控制台、自动化和后续 Web 使用同一路径。领域代码读有类型的只读快照，变更时替换。禁止每帧扫描反射、查字符串、读文件或发 RPC。

| 数据 | 必须承载的内容 |
| --- | --- |
| 参数定义 | 稳定键、中文名、分类、说明、类型、单位、默认来源、软范围、步长、硬约束、关联字段、作用域、权限、适用目标、生效策略、是否可导出 |
| 参数值 | 代码默认、本局基线、覆盖值、已生效值、来源、版本。窗口额外保存草稿。实际速度、当前血量等运行结果独立采样 |
| 目标 | 本机、全服、某位玩家、某个实体。用服务端稳定编号及生命或生成代次定位。声明允许的目标类型，失效时拒绝，禁止自动改到新角色 |
| 类型 | 布尔、整数、有限浮点、枚举、向量、颜色、曲线、定长或有上限的数组。时间优先整数毫秒，距离厘米，速度厘米每秒，角度为度，比例明确区分倍率与基点 |

同一字段只保留一个定义和生效来源。基线取当前项目初始化完成后的有效配置，包含 INI、启动覆盖及服务器下发值。玩法值按“本局基线 → 全服覆盖 → 允许的目标覆盖”依次解析。本地表现单独解析。重置移除指定层的覆盖，显示回退来源。允许手输超推荐范围值并提示，违反硬约束时整批拒绝。不可依靠静默限幅掩盖错误。

### 4.2 生效策略

| 时机 | 例子 | 必须保证 |
| --- | --- | --- |
| 本地即时 | 灵敏度、视野、UI、音量 | 下一次渲染读取新值，其他端不受影响 |
| 下一仿真步 | 跑速、加速度、重力 | 专服定义切换边界，预测重放能找回旧快照 |
| 下一次操作 | 攻击窗口、技能、工单、AI 预警、建造选位 | 在按下、获准、开工或进入阶段时锁定所需字段。进行中的操作沿用原值 |
| 重新计算 | 属性上限、负重、建筑承载 | 先模拟受影响集合和结果，再统一提交。若会丢物品、坍塌或损失状态，展示影响并要求显式确认或拒绝 |
| 重建对象 | 碰撞形状、依赖构造时数据的组件 | 显示待重建，先准备替代对象和校验结果，失败保留原对象 |
| 新世界 | 地表种子、星球直径、生成规则 | 保存下一局启动方案，显式启动新测试会话，三端重新核对地形。当前世界保持不变 |

结构布局、网络格式、固定容量和协议版本等编译约束应列出原因及改动路径。只能重建或重启的字段必须能看出“当前”和“待应用”的差别。尚无玩法消费方的参数登记为规划，禁止用空控件冒充已接入。

### 4.3 联机事务

1. **授权。** 仅开发构建显式开启服务，默认关闭。启动器为本次回环专服与指定操作端分发一次性凭据，通过各自子进程环境传递，不写命令行、日志或预设。服务端核对会话、回环连接和凭据后绑定连接权限，断开作废。每次写入再查角色和目标。无凭据的观察端不能自行提升权限。已有 `-GHCombatTraining`、`-GHFullBag` 和加入顺序均不授权。Shipping 禁用 UI、文件监听、指令、外部入口和写入处理，覆盖专服实际拒绝路径。
2. **提交。** 同一会话、目标、领域和生效策略构成一个原子批次。请求含 `SessionId / RequestId / Domain / Target / BaseRevision / Changes`。对依赖全服值的目标覆盖同时校验父版本。客户端立即展示草稿，本地连续预览，联网连续项合并为最新值，初值每秒最多 10 次且同一组只留一笔在途，松手后确保末值送达。强耦合字段、重算和重建只按“应用”提交。
3. **校验。** 先限制消息长度、条目数、数组规模和频率，再检查授权、对象代次、键、类型、有限性、范围、字段关系及基版。以整份候选快照校验所有依赖和受影响覆盖。拒绝项返回键、原因及最新版本。任何一步失败都不改变有效值、玩法状态和版本。
4. **提交与同步。** 游戏线程在约定边界原子替换，实际变更才递增该领域版本并通知消费者。回执含请求号、结果、有效值、版本和生效时点。建议结果含 `Applied / Pending / Unchanged / Invalid / Denied / Stale / TargetGone / Busy`。同一会话和连接按请求号有界去重，原请求重试返回相同结果，同号异参拒绝，淘汰后的旧号不能重执行。冲突时保留草稿并显示差异，禁止自动覆盖他人改动。
5. **恢复。** 公共预测和预览所需字段按域复制，个人数据仅同步本人，服务端内部参数仅向获准工具返回必要视图。回执和复制到达顺序任意，按版本合并，旧包不能覆盖新值。晚加入先取完整有效快照再启用依赖的预测和预览。缺版本时请求完整快照。每次记录操作者、目标、旧值、新值、版本、时间和结果。

**参数与状态分开。** 调整生命上限属于参数，补满生命、传送、生成野兽属于有权限的指令，查看当前血量属于监控。指令采用白名单和结构化参数，复用游戏的权威提交路径，单独去重和审计。禁止通用内存写入、任意对象属性写入和转发任意控制台命令。

### 4.4 三方共用的请求与回执样例

设测试会话为 S1，已授权连接甲，全服 `Placement` 版本 7，进入和退出距离为 10、15 cm。两个字段键分别为 `Building.SnapEnterCm` 和 `Building.SnapExitCm`。以下按顺序执行，均已到达可生效边界。P0 将这组数据做成共享测试样例，窗口模拟服务和专服真实裁决使用相同的期望值。

| 连接与请求号 | 基版 | 请求值（进入、退出） | 回执 | 生效版本与数值 | 窗口行为 |
| --- | ---: | --- | --- | --- | --- |
| 甲 41 | 7 | 14、20 | `Applied` | 8，14、20 | 清掉已确认的草稿，显示修改记录 |
| 甲 41 原包重发 | 7 | 14、20 | 原回执 `Applied` | 8，14、20 | 不重复写历史或触发重算 |
| 甲 41 改内容 | 7 | 12、20 | `Invalid` | 8，14、20 | 提示编号冲突 |
| 甲 42 | 7 | 12、20 | `Stale` | 8，14、20 | 展示草稿和新版差异 |
| 甲 43 | 8 | 21、18 | `Invalid` | 8，14、20 | 指出退出距离小于进入距离 |
| 乙 1，无写权限 | 8 | 12、20 | `Denied` | 8，14、20 | 只展示允许公开的信息 |
| 甲 44 | 8 | 14、20 | `Unchanged` | 8，14、20 | 无新历史 |
| 甲 45 | 8 | 移除两项覆盖 | `Applied` | 9，10、15 | 显示来源已回到本局基线 |

再模拟版本 9 的快照先到、请求 41 的回执晚到。窗口保持版本 9，旧回执仅用于结束对应请求。去重检查应在身份确认之后、基版检查之前执行。

## 5. 玩家体验参数覆盖清单

主 Agent 在 P0 建立 `GalaxyHaven/Tests/debug_parameter_catalog.json`，登记领域、稳定键、定义来源、实际消费位置、生效策略、测试名及状态。优先从注册信息生成清单，再补充仍硬编码、仅可重建、受协议限制和玩法尚不存在的条目。数值只在定义处维护。按领域扫描源码、配置、控制台变量和 UI 显示公式，核对预览、预测、裁决、表现和自动化是否各读一份。测试对比注册项与清单，查重、查缺失消费方和漏测项。以后新增体验参数同样登记。

下表列出第一轮检查入口。路径从游戏各模块的 `Private/` 起算，公开头另行标明。表中数字来自当前工作树，实施时重新核对。**这是一份排查起点，完成标准是现有玩法逐项有去向。**

| 领域 | 需覆盖的体验参数 | 实际接入点与注意事项 |
| --- | --- | --- |
| 相机、交互与输入 | 横纵灵敏度、瞄准倍率、FOV、肩位、距离、跟随、俯仰限制、长按、交互距离、连放 | Client `Planet/SGHPlanetView.cpp` 每帧重算地表 FOV，当前为 90° 减去瞄准权重乘 24°。改公式输入，区分星图。将已有 `gh.Build.RepeatSeconds / ReplySeconds / MovePixels / GroundMoveCm` 绑定至同一来源 |
| 移动、跳跃和重力 | 走跑蹲瞄、加减速、摩擦、转向、跳跃、空中控制、球形重力、滑铲门槛、翻滚曲线、冷却 | Gameplay `Planet/GHPlanetCharacter.cpp`、`GHPlanetMovement.cpp`。走 500、跑 700、蹲 220、瞄 300、起跳 460 cm/s。覆盖现有角色和新角色，不能只改构造函数 |
| 动作与技能 | 输入缓存、轻点、连击、蓄力分档、超时、前后摇、取消窗口、优先级、消耗、疾步与恢复 | `Public/Action/GHActions.h`、`Action/GHActions.cpp` 和表现端。按压起点锁定 200、600、1200、3500 ms 分档，连段窗口和进度显示使用相同快照 |
| 战斗、属性、装备 | 攻击力、命中时段、距离、格挡角、招架、韧性、生命体力、护甲、穿戴修正 | [GHTrainingRules.h](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Combat/GHTrainingRules.h)、`Combat/GHTrainingActions.cpp`、`GHTrainingBeast.cpp`。复用 `Valid()` 和启动时复制的规则。避免修改进程全局类默认对象。血上限同时检查营地、准星和血条 |
| 骑乘、动画和反馈 | 上下车距离、安全落点、坐骑速度、转向、相位、混合、手持姿态、震动、提示时长、音量、界面缩放 | Gameplay `Mount/`、Client `Mount/`、`Planet/GHWorkPose.cpp`、`GHToolPose.cpp`、`GHFlightHUD.cpp`。表现倍率和真实命中时间分开标记。未接入音效等项目归入规划 |
| 建造和拆除 | 探深、吸附进入与退出、抬高、法线、接触容差、射程、连放、旋转和工具范围 | `Building/GHBuildRequest.cpp`、`GHPlacementQuery.cpp`、`GHBlockRequest.cpp`。统一走 `GH::Building::Tuning(World)`。启动时沿用 `Normalize()`，运行时先严格校验。放置与积木射程按语义归并，避免按数字批量替换 |
| 物理与战损 | 材质耐久、伤害、承重、质量、断裂、爆破、冲量、绞盘和残件 | `Building/GHBlockMaterial.cpp`、`GHBuildingSupport.cpp`、`GHBuildingPhysics.cpp`、`GHWinchPhysics.cpp`。区分未来命中与现存结构重算。尺寸、接头编码和格表容量先查网络约束 |
| 地形与世界 | 工具半径、深度、刷子步长、采集产出、坍塌、球形重力、种子、直径、环境表现 | Client `Planet/GHBrushTarget.cpp`、Gameplay `Planet/GHHomeTerrain.cpp`、`GHHomeSupport.cpp`、`Galaxy/GHGalaxyGameState.cpp`。预览与权威选格一致。新世界选项不重写已修改的地表 |
| AI 与刷新 | 感知、追击、丢失目标、攻击距离、预警、恢复、移动、数量和刷新周期 | Gameplay `Combat/GHBeastAI.cpp` 管训练兽，Server `Planet/GHWildlife.cpp` 管野兽。当前阶段保留已警告对象和计时，下一阶段读新参数。实例数据不能写到共享 StateTree 任务 |
| 背包、生产与经济 | 容量、堆叠、箱子距离、采集冷却、配方、工单、掉落权重、奖励、交易价格、任务条件 | `Public/Inventory/GHMaterials.h`、`Journey/GHJourneyPlans.cpp`、Server `Journey/GHJourneyService.cpp`。工单结束时间、定时器、取消退款共用开工快照。报价版本只约束相关交易，调价不能中断松键或改变已结算奖励 |
| 网络与性能 | 帧率上限、延迟、抖动、丢包、校正次数、同步字节、帧耗时 | 复用 `Tests/verify_journey.py` 的延迟参数。标明本机、专服或全端，实测引擎允许热改的范围。只读指标独立展示 |

**移动预测是首要联机风险。** `FPlanetMove::SetMoveFor/PrepMoveFor` 目前保存按键和 `Step`。扩展保存移动参数版本和重放所需数据，跨版本禁止合并。服务端决定切换边界，按自己的版本历史验证移动，不信任客户端自选旧版本。收到晚包时按对应版本重放，超出历史则权威校正并重新同步。滑铲、翻滚启动时锁定时长与速度曲线，位移、动作相位和闪避判定读取同一份值。重放不得再次扣费或触发伤害。

**建造请求也要核对参数。** 预览捕获 `PlacementRevision`，请求携带该版本，旧预览提交后返回 `Stale` 并重新试放。参数版本与建筑、地形、库存版本互相独立。单纯改吸附不能增加后三者，不能丢失已建构件、残件或历史。

## 6. 预设、调试指令与复现

### 6.1 调参工作流

预设存放在 `Saved/DebugTools/Presets/`，布局与自动加载选择按客户端实例分开保存。基线来自本局启动配置。保存到预设不会修改 `DefaultGame.ini` 或正式存档。导出候选配置时附单位、基线差异和来源，供项目评审后纳入正式默认值。

~~~json
{
  "schemaVersion": 1,
  "name": "建造宽吸附",
  "groups": [
    {
      "domain": "Placement",
      "scope": "World",
      "values": {
        "Building.SnapEnterCm": 14,
        "Building.SnapExitCm": 20
      }
    }
  ]
}
~~~

- 导入先解析临时副本，显示差异、目标、权限、版本和生效时间。未知键、重复键、类型错误、硬约束错误或不兼容格式均明确拒绝。预设只保存参数，不保存凭据、运行对象指针、指令和历史请求号。应用时重新绑定目标、读取当前版本并生成新请求。
- 支持保存 A/B、切换、恢复单项或分类、撤销和重做。一次拖动记作一次历史。还原时走同一校验链，版本冲突先展示差异。跨权限、跨领域拆成显式分组，预检全部通过后才按组提交，分别展示结果。若部分失败，可按版本撤销已成功的可逆组。撤销参数不会复活怪物、恢复已坍塌建筑或返还已消费物品。
- 仅监听主动选中的预设文件，合并短时间重复通知。临时文件写完再原子替换，忽略自己的写入。半写、读失败、重复内容或过期版本保留上一份有效快照。允许安全连续项自动应用，重建、破坏性重算和新世界只生成待确认差异。

### 6.2 三类工具

| 工具 | 交付内容 | 验收重点 |
| --- | --- | --- |
| 调试指令 | 补血、无限体力、无敌、飞行、传送、增减物品、生成和刷新目标、清理选定建筑、时间倍率与暂停 | 每项定义目标、前置、执行、恢复和失效条件。影响其他玩家或全服须显式显示范围。暂停后仍有可用的恢复通道。失效角色不继承临时状态 |
| 监控和绘制 | 实时速度、动作时间线、命中窗口、碰撞、吸附候选、支撑关系、AI 范围与路径、移动轨迹和网络校正 | 工具窗显示图表与事件，空间图形按需画在对应游戏视口。按对象订阅，初始采样 10 Hz，有限环形缓冲，关闭后停采。服务端数据按权限和可见性裁剪 |
| 自动化与回放 | 记录构建标识、种子、基线、目标代次、相对仿真时间、操作、有效版本、判定和结果摘要 | 在新测试会话按相对顺序复现。先比离散判定、版本和状态，再按预先声明的容差比物理量。首个分歧给出时间和字段。默认只回放参数与安全测试输入 |

### 6.3 可选 Web 窗口

P5 另提供显式启用的本机 Web 入口，方便外部浏览器和批量脚本。独立 Slate 窗口全程不依赖浏览器。适配器只连接已授权的客户端调试服务，复用相同的定义、批次、回执和订阅。限本机回环、短期会话授权和受信来源，默认不监听，断开时释放订阅。禁止直接访问专服内部对象、读写任意文件或调用系统命令。用相同预设和拒绝样例对照原生窗口、Web、控制台和脚本的最终结果。

## 7. 多 Agent 派工与合流

**主 Agent 保留集成权。** 默认主 Agent 加甲、乙、丙三名子 Agent。可用槽位减少时按依赖顺序串行补齐。每次派工给出契约版本、文件清单、验收编号和共享样例。先让各方读取工作树中最新内容。原文件已有改动时按现有实现增量修改，发现同一处正在被他人编辑时协调所有权，禁止整文件替换、回退或清理对方的工作。

主 Agent 独占 `*.Build.cs`、目标文件、公共契约头、RPC 声明、控制器、GameState、模块入口、`SGHPlanetView.*`、`Scripts/workspace.py`、`Tests/verify_journey.py`、参数清单、根 README 和本任务书。领域文件只有分配到该批的负责人可写。旧代码跨领域时由主 Agent 接线。子 Agent 各写独立测试文件，禁止同时构建同一 UE 工作区、安装依赖或开服。

| 批次与前置 | 甲 | 乙 | 丙 | 主 Agent 合流与通过条件 |
| --- | --- | --- | --- | --- |
| P0 起步 | 只读盘点 Client 与窗口 | 只读盘点 Gameplay 的硬编码与配置 | 只读盘点 Server、权限和测试 | 记录两仓库基线，创建参数清单、共享类型、查询和提交接口、模拟回执与固定样例。先把第 8 节 T1–T3 的判定写成测试，再冻结第一版契约 |
| P1 依赖 P0 | Client `Debug/GHDebugWindowSubsystem.*`、`SGHDebugPanel.*`，窗口与基础控件 | Gameplay `Private/Debug/`，注册、校验、分域快照和通知 | Server `Private/Debug/`，授权、去重、提交与审计 | 接启动器、RPC、复制和三个真实消费点。T1–T5 通过，能看到独立窗口和游戏结果，才算首批可用 |
| P2 依赖 P1 | Client `Debug/Presets/`，完整控件、搜索、收藏、A/B、文件监听 | Gameplay `Planet/GHPlanetMovement.*`、`GHPlanetCharacter.cpp`、`Mount/`，移动重放和骑乘 | Gameplay `Action/`、`Combat/GHTraining*`，战斗、输入与属性快照 | 接相机、输入、动画与 HUD，协调跨域的翻滚判定。T6–T7 与原有动作、骑乘、战斗用例通过 |
| P3 依赖 P2 | Gameplay `Building/`、Client `Building/`，建造、战损和绞盘 | Gameplay 地形、`Combat/GHBeastAI.*`、Server `Planet/`，地形、世界与 AI | Gameplay 与 Server `Journey/`、背包规则，经济、配方、工单和掉落 | 接剩余 UI、工具和网络参数。逐项核对第 5 节，补上遗漏。T8 及相应原有回归通过 |
| P4 依赖 P3 | Client `Debug/Inspect/`，实测图表和空间绘制 | Gameplay `Private/Debug/Inspect/`，采样、订阅和指标 | Server `Private/Debug/Commands/`，状态修改、场景控制与恢复 | 接受限控制台指令、权限和退出清理。T9、T11 通过 |
| P5 依赖 P4 | 可选本机 Web 窗口与差异视图 | 记录、重放与批量参数脚本 | 独立黑盒用例、性能与发布隔离检查 | 接适配器，跑 T10–T11、完整回归及真窗验收。更新游戏 README 和第 9 节，交付使用命令和限制 |

每批先交付可以编译的接口，再启动依赖实现。主 Agent 同时编写集成测试和接线。需要改共享字段时，先更新契约、样例和失败测试，再通知受影响的 Agent。子 Agent 退出前按下面格式回报，主 Agent 复核差异与实际行为后才更新进度。

~~~text
任务编号 / 独占文件 / 依赖的契约版本
用户可观察到的变化 / 已接入的稳定键与真实消费点
测试名称、命令、实际结果和日志 / 尚未验证的内容
需要主 Agent 接入的具体位置 / 冲突、风险和下一步
~~~

## 8. 验收样例与执行命令

### 8.1 固定样例

种子 2026，使用全新测试会话和默认配置。甲获准写入，乙为观察端。每项先记录基线。所有拒绝分支都核对版本、状态、资源和实际效果保持不变。下表的 T 编号为验收编号。

| 编号 | 操作 | 可判定结果 |
| --- | --- | --- |
| T1 真窗口与焦点 | 运行带开关的双端，交替 F10、最小化、关闭重开，移到不同 DPI 的副屏。蓄力、冲刺、背包拖放、连放时分别切窗 | 首次只有甲自动开工具窗，每端最多一个，工具能独立移动，游戏继续运行。无卡键、误攻击、误放置或重复扣料。切回需要新按下。断线、换角色、退出后无失效引用、旧目标和残窗 |
| T2 本地即时 | 地表非瞄准时将 `Camera.BaseFovDeg` 从 90 调到 100，再瞄准并恢复 | 甲连续多帧为 100°，完全瞄准后为 76°，乙非瞄准时仍为 90°。恢复后回到本局基线，专服没有写入流量 |
| T3 世界热改 | 新摆件未锁定，只有一个偏离 12 cm 的对齐候选。将进入与退出阈值从 10/15 改为 14/20 cm，再提交非法的 21/18 cm | 首次不吸附，合法批次后吸附，已锁定时偏离 20 cm 保持，超过 20 cm 脱离。非法批次整笔拒绝。两端与专服值一致，旧预览拒绝，地形 CRC、存量建筑、建筑版本与库存不变 |
| T4 权限与重复请求 | 在关闭服务、观察端、过期会话和旧目标上写入。重试同号请求，再换内容重复该号。提交陈旧基版、非有限数、错误类型、超限数组 | 无权限写入全部失败。合法重试只提交一次并返回原回执，同号异参拒绝。两名已授权测试操作者竞争同一基版时只成功一笔。无越权读取他人私有数据 |
| T5 下一招与晚加入 | 开启训练，无遮挡、无减伤、目标血量充足。双段攻击第一段结算后用测试钩子把 `Combat.MultiHit.Power` 从 20 改为 25。乙晚加入或重连 | 当前两段仍为 20、20，下一招为 25、25。重试不重复伤害。乙取得最新公开快照，无需播放旧命令。用测试时钟或第二个窗口驱动，避免攻击者切窗取消动作 |
| T6 预测与边界 | 带延迟冲刺中把 `Movement.SprintSpeedCmS` 从 700 调到 760，再于翻滚中改时长。覆盖分档前后 1 ms、预测回退和重新生成角色 | 正常平地持续快跑时，专服与甲的限速值一致，实测速率收敛，乙看到相同移动。旧动作不跳相、无重复扣费和持续校正。记录版本、校正次数、峰值误差并与无改参基线对照 |
| T7 预设与撤销 | 导入第 6 节 JSON、拖动多次、切换 A/B、撤销重做。模拟文件写一半、重复保存、旧格式和远端同时变更 | 一次拖动只生成一条历史，末值生效，重复内容无新版本。错误文件无部分生效，冲突可见。恢复移除覆盖，重开普通会话仍取项目原始配置 |
| T8 领域回归 | 野兽与可见玩家相距 11 m，感知 1000 改为 1200 cm。买金属 15 改为 18。工单进行中改 3 s 时长。对既有建筑调承载，修改新世界种子 | 下次感知才发现玩家，旧报价拒绝且余额不变，新报价只扣一次。当前工单按原时长和材料结算。拒绝承载重算时现场不变。新种子仅作用于新服，三端地形一致 |
| T9 指令与监控 | 对指定目标补血、发物品、画碰撞和攻击段，再重放请求、切换目标、关闭监控、注销权限 | 只有指定对象变化一次。未授权端无私有信息。关闭后绘制、采样与流量停止。恢复调试状态不破坏正常增益 |
| T10 同源与复现 | 相同基线分别从窗口、控制台、脚本和 Web 提交合法及非法批次。在新会话回放同一序列 | 生效值、拒绝原因和操作顺序一致，报告首个分歧。禁用 Web 时没有额外监听，工具窗仍可用 |
| T11 性能与发布 | 固定场景、帧率上限、构建和网络条件，比较未启用、开启空闲、连续拖动、绘制四组。检测 Shipping 和未授权开发服 | 记录游戏线程与 Slate 帧耗时中位数和 P95、采样时长、RPC 次数、字节、内存及关闭后残留。未启用时无调试轮询或流量。发布目标无法打开工具或改值。缺打包环境时单列未验证项 |

### 8.2 当前可用的基线命令

在 GalaxyHaven 根目录使用 PowerShell。本机引擎位于 `../ThirdPart/UnrealEngine`。按改动范围分批构建，最终覆盖编辑器、Client、Server，涉及 Game 时加该目标。发现已存在的失败先记入基线。

~~~powershell
$env:UE_ROOT = (Resolve-Path ..\ThirdPart\UnrealEngine).Path
python Tests/check_layout.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Scripts/workspace.py build client
python Scripts/workspace.py build server
python Tests/verify_journey.py TrainingServer Guard MultiHit Actions Traversal Mount
python Tests/verify_journey.py SnapPlacement PlacementReplay LateJoin HomeReopen
python Tests/verify_journey.py BeastAI Wildlife TransactionReplay Mill Terrain BlockRepair
python Tests/verify_journey.py Actions --max-fps 60 --lag-ms 30 --variance-ms 10
~~~

若改动 GameTools，在库根目录按 [构建说明](README.md#构建与测试) 运行 `cmake -P build.cmake`，确认构建、CTest 和安装，再在游戏仓库验证消费。按领域加跑对应已有用例。当前 `workspace.py build` 使用 Development，不能据此声称已验证 Shipping。

### 8.3 实施时新增的命令

以下命令已接入。Windows 也可以将 python 换成 python3.14。自动化复用 [verify_journey.py](../GalaxyHaven/Tests/verify_journey.py)，每例独立空服，按用例授权，不关闭原有校验。`DebugCombat` 专服额外传入已有的 `-GHCombatTraining`。`DebugLateJoin` 先等甲的版本生效再启动乙。关闭服务、仅甲授权、双人授权分别用 DebugDisabled、DebugAuthority、DebugRace 建会话。DebugServer 在专服上验证规则与恢复。

~~~powershell
python Scripts/workspace.py run multiplayer --seed 2026 --debug-window
python Tests/verify_journey.py DebugServer DebugLocal DebugAuthority DebugRace DebugPlacement DebugCombat DebugLateJoin
python Tests/verify_journey.py DebugMovement DebugSprint --max-fps 60 --lag-ms 30 --variance-ms 10
python Tests/verify_journey.py DebugPreset DebugDomains DebugCommands DebugWorld DebugReplay DebugCatalog
python Tests/verify_journey.py DebugDisabled DebugInspect --max-fps 60
python Tests/check_debug_catalog.py
python Tests/check_debug_isolation.py
python Tests/test_debug_replay.py
python Tests/verify_debug_web.py
~~~

真实窗口命令与自动化分开运行。现有自动化使用 `-RenderOffscreen`，无法证明桌面焦点、跨屏、DPI 与窗口位置正确。T1 需在可见桌面操作并留记录，单屏环境只标记已实测部分。联调日志在 `Saved/Logs/NetDebug-*/`，自动化日志在 `Saved/Logs/P01-<case>-*/`。记录日志目录、用例名和结果摘要，避免只凭进程返回码判定通过。

## 9. 执行记录与续做

起点为 GameTools 806a183 与 GalaxyHaven 05be122，保留两边既有工作树改动。本机 Win64，Python 3.14.6，UE_ROOT 指向 ThirdPart/UnrealEngine。下表分开记录实现与验证。

| 批次 | 状态 | 已实现与已验证范围 | 证据或接续点 |
| --- | --- | --- | --- |
| P0 契约与清单 | 已验证 | 定义、分域候选快照和版本合并、整批拒绝、三方样例、增量缺版恢复，Debug.Contract 通过 | 布局 12/12，规则库 67/67、游戏消费 4/4，见 Saved/Logs/DebugToolsBaseline.log。沙箱 MSBuild 卡住后改为本机构建 |
| P1 新窗口与热改 | 已通过单屏与联机验证 | 编辑器和独立服务端已构建，扩展后 8 项专服测试通过。双端 DebugLocal、DebugAuthority、DebugPlacement、DebugCombat 与 DebugLateJoin 通过，建造非法 21/18 保持版本 1 | DebugMerge4.log、DebugDevserver.log、P01-DebugServer-hdnd01ss、P01-DebugPlacement-_mvm0zdr、P01-DebugLocal-pod14oe6。首次开服等待 UBT 超时，测试进程跳过重复 SDK 初始化后重测通过 |
| P2 手感与预设 | 预测和预设已通过 | 预测、骑乘、动作、训练、历史和预设已接。60 FPS，双端与服务端发包各延迟 30 ms、浮动 10 ms。DebugSprint 和原有 Actions 均通过 | 最终 P01-DebugSprint-05876dmw 实测本端 700.00→760.00，旁观 699.84→759.78 cm/s，校正峰值 1.29 cm。新版 DebugPreset 双端通过。移动冷却测试将单精度比较容差显式设为 1 µs 后重跑通过 |
| P3 全领域接入 | 逐键验证已通过 | Tests/check_debug_catalog.py 生成 186 项参数，静态引用检查无缺失。Debug.World、Debug.JourneyRules、双端 DebugDomains 已过。承载与耐久候选校验 Debug.Structure 已过 | DebugCatalog 在真实双端完成 186/186。首次运行发现文件替换竞态，已增加限时重读，并在写下一笔前消费旧回执 |
| P4 指令与观察 | 联机与回收已通过 | 14 项命令、监控与场景绘制、目标代次和断开恢复。专服 DebugAuthority、双端 DebugCommands、DebugDisabled 与 DebugInspect 已过 | P01-DebugInspect-lda542ho，60 FPS 下首端开启面板空闲 / 拖动 / 绘制的游戏线程 P95 为 3.217 / 3.348 / 2.465 ms。新版 DebugCommands 通过，含地基拆除、生命恢复、提前刷新和回落点 |
| P5 自动化与扩展 | Web、脚本与实服回放已通过 | 本机 Web、回执录制、参数回放、脚本与隔离检查。两局 CRC 2d8891fe，4 笔已确认参数的顺序、版本与结果一致 | DebugIntegration1.log、DebugBridge-c_xxrf78 与 DebugBridge-dc8_zxot。回放单测 7 项、隔离检查 7 项、浏览器页面测试通过。桌面结果见下文 |

### 9.1 合并后验收

- **桌面 T1**　DebugVisible7.log 与 DebugBridge-cwb4crdn。使用 Win64 Development 编辑器、可见 D3D11 双端、窗口模式，两个游戏进程均已落地，三端 CRC 2d8891fe。系统只列出一个额外的 Client1 调试窗。实际点击「地表视野」滑块后读数 90 → 100、回执 Applied v1，点击撤销恢复 90、回执 Applied v2。进入监控看到速度、帧率和网络。关窗后两个游戏窗口仍在，游戏按 F10 重新创建调试窗并保留 v2。最小化后用 F10 唤回同一窗口。未在异 DPI 的双物理屏之间拖动，未逐种复现所有长按、拖放和断线组合。
- **多端 T2–T5**　DebugMain7.log。P01-DebugServer-2u0gs18c 的 8 个测试均通过。P01-DebugRace-efcftu4r 两名授权操作者分别收到 Applied 与 Stale，实测两端 v1、吸附进入值同为 14 cm。P01-DebugLocal-5i1yo2zw 连续四帧实测 100°，瞄准收敛至 76.008°，另一端 90°。控制台合法、越界和复位均通过。该场次仅两次握手与两次初始快照，零调参提交 RPC。
- **移动 T6**　DebugLatency8.log，限帧 60，专服和各客户端发包延迟 30 ms、浮动 10 ms。调速后再修改翻滚时长，双方版本 2。操作者校正计数基线 1、结束 1，峰值 1.29 cm，翻滚相位 0.04 到 1.00。另一端采样 0 到 2，峰值 0.16 cm，相位 0.07 到 0.97。校正计数是各客户端的测量结果，不承诺任意网络条件下都没有校正。
- **原有游戏**　DebugGameplay.log 中 TrainingServer、Guard、MultiHit、Actions、Traversal、Mount、BeastAI、Wildlife、TransactionReplay、Mill、Terrain 全部通过。此批基于 DebugMerge5，后续新增界面和建筑重算另测。DebugOriginal7.log 中 Server、WildServer、WildCombat、CraftAndWear、HarvestRace、FightAndLoot、QuestTradeSkill、PackActions、FieldPack、BlockBridge 通过。DebugStructures7.log 中 23 项建筑专服测试，以及 SnapPlacement、PlacementReplay、LateJoin、HomeReopen、BlockRepair、Impact 均通过。合计覆盖 verify_journey.py 的全部 22 个默认场景和另 6 个场景。
- **调参覆盖 T7–T8**　DebugBridge7.log 和 DebugBridge-ksnnrb8l。改善回执文件替换后，再跑 DebugEveryKey8.log，DebugBridge-6e0dlwpq 也通过 186/186，未见文件争用重试警告。25 个领域 186 项，每项通过生产适配器检查越界不写、允许的修改、两端值与版本、清除覆盖。按生效时机分为本机 29、下一仿真步 22、随操作或阶段切换 126、重算 7、新服候选 2。逐项测试验证了入口、同步和复位，不能说明每个键的最终画面或物理结果都经过人工检查。DebugBridge-a4mr9xkz 的新服指定种子 20261219 和直径 204 m，三端 CRC e1293dc5，后续候选 42 保留原世界。
- **指令与监控 T9**　P01-DebugCommands-lsxot122 测试物品、个人快跑与恢复、建地基和拆除去重、召唤、拒绝提前刷新存活目标、受伤补满、击败后刷新、本人传送。专服另验临时状态跨目标、跨连接隔离、飞行、倍率、暂停和注销恢复。DebugInspect 校验监控采样、实际绘制开关、离开页面停绘以及关闭后窗口引用释放。真实桌面另验监控页显示。未做长期内存泄漏压力测试。
- **复现 T10**　DebugBridge-tad6et60 和 DebugBridge-71k70jhe，默认世界各有两个真实客户端。Web 拒绝错误会话、错误来源、非法阈值和过期版本，录制 4 笔确认后修改并在第二局回放一致。脚本只回放已确认的参数，不重放指令或整局操作。DebugPlacement 实测两次提交 120.0 B、两次结果 122.2 B、两端各一份增量合计 72.8 B，初次两份快照合计 7679.2 B。统计为 UE 日志中的 RPC 大小，未计传输层封包。

### 9.2 本次覆盖边界

下表由本轮[参数清单](../GalaxyHaven/Tests/debug_parameter_catalog.json)汇总。列中的热改包含即时、下一步和按操作或阶段切换。重算和新服候选分列统计。每项都在 DebugCatalog 做过两端写入与恢复测试。静态索引中的场景名是该领域的回归入口。

| 领域 | 热改 | 重算 | 新服 | 代表键 |
| --- | ---: | ---: | ---: | --- |
| Audio | 1 | 0 | 0 | `Audio.MeleeVolume` |
| BuildInput | 4 | 0 | 0 | `Building.RepeatSeconds` |
| Building | 2 | 0 | 0 | `Building.ShotDamage` |
| Camera | 16 | 0 | 0 | `Camera.AimDistanceCm` |
| Combat | 17 | 0 | 0 | `Combat.MultiHit.Power` |
| Crafting | 6 | 0 | 0 | `Crafting.OrderDurationMs` |
| Dash | 4 | 0 | 0 | `Dash.Cost` |
| Economy | 6 | 0 | 0 | `Economy.BuyMetalPrice` |
| Harvest | 3 | 0 | 0 | `Harvest.WoodYield` |
| Inventory | 5 | 2 | 0 | `Inventory.WoodLimit` |
| Journey | 3 | 0 | 0 | `Journey.CampReach` |
| Loot | 3 | 0 | 0 | `Loot.LootOne` |
| Melee | 18 | 0 | 0 | `Melee.LightMs` |
| Movement | 23 | 0 | 0 | `Movement.SprintSpeedCmS` |
| Network | 4 | 0 | 0 | `Performance.MaxFPS` |
| Physics | 8 | 0 | 0 | `Building.BlastSpeed` |
| Placement | 11 | 3 | 0 | `Building.LiftStepCm` |
| Presentation | 3 | 0 | 0 | `UI.SurfaceScale` |
| Quest | 2 | 0 | 0 | `Quest.QuestTarget` |
| Terrain | 10 | 0 | 0 | `Terrain.ReachCm` |
| TerrainUI | 1 | 0 | 0 | `Terrain.FeedbackMs` |
| Training | 6 | 0 | 0 | `Training.WindupMs` |
| Vitals | 4 | 2 | 0 | `Vitals.RecoveryStartMs` |
| Wildlife | 17 | 0 | 0 | `Wildlife.DetectionCm` |
| World | 0 | 0 | 2 | `World.TerrainSeed` |
| **合计** | **177** | **7** | **2** | **186 项** |

- **受限**　已有结构的承载调整和复位先按地基试算，可能坍塌则拒绝。同材质有损坏格时拒绝变更最大耐久。质量和碰撞形状这两类没有安全的在线重建流程，接入重建的注册键为 0。网格、接头布局、复制容量和生成器版本属于构建约束。地形直径和种子只写下一局的候选值。
- **参数类型和目标**　当前注册值均为有限数值，支持整数和小数。7 组关联编辑包括相机、吸附、连放、翻滚、蓄力、双段命中与掉落。布尔与模式选择用于实际指令。个人跑速覆盖限定角色和生命代次。其他参数按本机或全服分组。没有开放任意实体字段写入，也没有无消费方的通用颜色、可变长数组和自由曲线编辑器。
- **规划和验证边界**　天气、完整音频混音、载具系统随玩法开发接入。注册表中静态消费缺失 0 项，逐键读写未测 0 项。没有统计未注册硬编码的总数。外部网页只提供参数编辑。已有程序动画混合、出拳幅度、地表界面缩放及提示音量可以调整，整套动画和音频资源的替换不在本轮验证范围内。

### 9.3 构建与隔离

- GameTools 基线 806a183，仅写入本任务书。GalaxyHaven 开工时为 05be122，验收时为 5974565。保留既有配置和其他任务的工作树修改。没有更改引擎源码或 GameTools 的实现、版本锁和历史文档，未提交、推送。
- 依赖和工具测试以 DebugToolsBaseline.log 为准。Python 布局 12/12、脚本回放 7/7、隔离和桥接 7/7。DebugBrowser7.log 为浏览器加载真实调参页面、使用确定性测试后端的结果。真实 UE 桥接另由 DebugReplay 验证。
- **完整开发构建**　Win64 Development，编辑器、独立客户端与独立专服分别见 DebugFinal8Editor.log、DebugFinal8Client.log、DebugFinal8Server.log。构建期间两次遇到头文件和编译单元改动不同步，冻结接口后重编均通过。真实联机验收使用编辑器的专服与独立图形客户端进程。
- **发布单文件编译**　完整构建计划导出后确认，当前没有已烹饪的 Shipping 游戏。Client 与 Server 全量构建分别需 1144、1107 个动作。使用 UE Build.bat 的 -SingleFile 编译受影响入口，客户端与服务端各 6 个文件，分别见 DebugShipObjectsClient.log 和 DebugReleaseEntryServer.log。首次专服编译发现拒绝后逻辑不可达，现已用编译分支剔除写入实现。合并 Game 目标 Development 同样编译了 9 个入口文件，见 DebugGameEntry.log。该检查不执行完整 Game 或 Shipping 链接、烹饪、打包或启动。发布包内拒绝工具及网络请求的实际行为仍需打包验证。

### 9.4 性能实测 T11

见 DebugProfile8.log、P01-DebugDisabled-9eultz7x 和 P01-DebugInspect-lda542ho。编辑器 Development，种子 2026，两端 D3D11 离屏各 1000 × 720，限帧 60，无模拟延迟。独立运行这一组，没有同时编译或运行第二组游戏。下表取首端，预热 12 帧，每状态至少 60 个样本。耗时与常驻内存写为中位数 / P95，最后一列为含正常玩法的收发速率中位数。

| 状态 | 帧数 / 秒 | 游戏线程 ms | Slate ms | 常驻 MiB | 收 / 发 B/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| 普通联调，未授权 | 61 / 1.017 | 1.924 / 2.183 | 0.426 / 0.558 | 2865.2 / 2865.5 | 3235 / 4190 |
| 已授权，未开窗 | 60 / 1.000 | 1.913 / 2.210 | 0.436 / 0.542 | 2810.8 / 2811.9 | 3747 / 4259 |
| 空闲 | 61 / 1.016 | 2.949 / 3.217 | 1.281 / 1.409 | 2826.2 / 2826.8 | 3669 / 4192 |
| 连续拖动本机视野 | 61 / 1.017 | 3.164 / 3.348 | 1.531 / 1.645 | 2829.2 / 2833.4 | 3737 / 4278 |
| 开启轨迹与碰撞绘制 | 61 / 1.016 | 2.242 / 2.465 | 0.699 / 0.757 | 2831.5 / 2834.9 | 3694 / 4259 |

相同进程开窗空闲、拖动、绘制的游戏线程 P95 分别比未开窗高 1.007、1.138、0.255 ms。各组帧时间中位数均为 16.667 ms。普通联调的调试 RPC 为 0。调试局只有两次握手合计 78.6 B 与两次快照合计 7679.2 B，连续本地修改、监控和画图没有产生额外调试 RPC。关闭后确认无工具窗口或面板引用，监控停绘。样本时间短，普通联调还是独立进程，常驻内存不能用来推断长期泄漏或峰值预算。

### 9.5 交付结论

主 Agent 与三名子 Agent 并行开发并由主 Agent 合并验证。P0–P5 均有可用实现。17 个调试场景、22 个默认场景和 6 个额外建筑场景累计 45 个不同场景通过。按场景名去重，未将其中的单条专服断言、重复执行或两端的相同用例重复计数。日志在 GalaxyHaven/Saved/Logs/，按上述文件名和会话目录定位。最后一次校正发布编译分支及补全头文件后，已复跑限帧延迟、禁用服务与监控测试。DebugConfirm8.log 再次通过全部 8 项专服用例、双端指令和 4 笔实服回放。

尚未在异 DPI 双实体屏、完整打包的 Shipping 客户端和专服上验收。异屏测试继续按 T1 检查跨屏、拔屏、输入中断和重连，发布测试按 T11 验证带调试开关仍无法显示、授权或写入。对照第 9.2 节的限制扩域时，先增加真实消费与候选校验，再刷新清单和自动化。
