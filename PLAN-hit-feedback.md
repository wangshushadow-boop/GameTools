# GalaxyHaven A7 战斗打击感与命中反馈系统

> 多 Agent 开发任务书 v1.0 · 2026-12-19 · 状态为待实施。本文给出设计、拟新增接口和验收要求，未宣称 A7 已开发或通过测试。文档放在 GameTools 根目录，游戏实现放在平级 [GalaxyHaven](../GalaxyHaven/README.md)。阅读顺序为 [动作方案](PLAN-animation.md)、[近战输入](PLAN-melee-input.md)、本文。

**玩家应该能闭眼听出挥空和命中，睁眼看出接触位置、第三击和满蓄的力度。** 甲贴近训练兽，空手两拳后按住左键，等满蓄提示再松开。乙能看见起手、接触、受击和收势，生命依次变为 100、75、15。甲看见三次实际伤害，只有甲的镜头响应自己的命中。换剑退到拳头够不着的位置仍可劈中，再退一步只剩破风声。蓄力中翻滚、切换工具、失焦后均不能补出一刀。

## 1. 可直接交给 Codex 的指令

~~~text
按 GameTools/PLAN-hit-feedback.md 在平级 GalaxyHaven 实施 A7.0–A7.7，先核对两个仓库的 AGENTS.md、README、实际工作树和第 2 节前置条件。保留现有未提交的近战、快捷栏、建造、界面及打包工作，不重置或顺带重排公共文件。按第 9 节使用多 agent 并行，主代理先完成 A7.0 的共享契约和基线，再分发各自的文件范围。无独占写权的改动给主代理接口说明和建议补丁。
先做一个空手第一击的完整联机流程，证明松手只启动动作、窗口内一次结算、挥空没有命中反馈、两端无重复，再扩展到连段、三档蓄力、长剑、野怪、弓箭和反击。每次合并后重新构建并检查固定时钟与实际键鼠用例。按第 10–11 节完成专服、两个独立图形客户端、F10 热改、帧率和延迟矩阵、回归与证据回填。禁止用直接扣血、放宽断言或只播放特效代替玩家路径。人工试玩没有完成就标为待验。仅交付 A7 相关代码、必要资源、测试、参数目录和说明，未经要求不提交。
~~~

**范围和交付顺序**

| 阶段 | 交付 | 合并门槛 |
| --- | --- | --- |
| A7.0 | 现状基线、共享类型、参数键、空测试场景和事件接口 | 两仓边界明确，空接口无运行副作用，原有测试通过 |
| A7.1 | 普通近战从松手即时伤害迁移至接触窗口，按武器及球面空间验命中 | 空手首击、遮挡、打空、重复请求、跨帧窗口可复现 |
| A7.2 | 姿态相位、局部顿帧、镜头与减弱设置 | 图形测量可见接触时刻，输入及其他角色不冻结 |
| A7.3 | 空挥、拳击、剑击、格挡及材质音色 | 命中、落空、拒绝可盲听区分，资源缺失安全 |
| A7.4 | 分级受击、野怪短硬直与受限击退、重击抬升 | 无穿墙、跌出地表、无限硬直或死亡后移动 |
| A7.5 | 接触特效、剑轨、伤害数字和遮挡裁剪 | 实际伤害与位置正确，旁观者读得清，关闭表现不改结算 |
| A7.6 | 联机结果、预测校正、乱序和去重、旧反馈迁移 | 与 A7.1 同批做首击，最后覆盖弓箭、反击、重生、晚加入 |
| A7.7 | 调参、监控、自动化、实机证据与交付 | 参数随各阶段接入，按第 11 节逐项签收 |

编号表示职责。A7.1、A7.6 和测试从第一批就一起落地。首版锁定单个目标，每招只伤一次。保留开发服双段练习的独立语义。范围不包括 PvP、多人群伤、自由锁敌、历史回滚、处决、玩家强制击飞、改造背包或建筑伤害系统。

## 2. 开工前核定的事实

核对时 GameTools 为 `60a2223`，GalaxyHaven 为 `ec9ce2d` 加本地近战改动。**只检出这两个提交不足以复现当前输入基线。** 在两个仓库分别记录 `git status --short`、`git diff --stat`、`git diff --cached --stat`、`git rev-parse --short HEAD`，确认 `MeleeInputNetworkTest.cpp`、`MeleeCancelNetworkTest.cpp`、`LogGHMelee`、`ChargeTraining`、`bMeleeDash` 和 `Melee.WarnMs` 是否在工作树或后续提交。若缺失，先找已保存的近战分支或提交，在可用工作树集成，记录差异。不要拿旧版覆盖用户工作。以下链接指当前源码，拟新增名称以“新增”标示。

| 现有入口 | 核实结果与迁移约束 |
| --- | --- |
| [地表输入](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/SGHPlanetView.cpp)、[装备](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Planet/GHEquipment.cpp) | 环视下左键归属在按下时确定。空手或长剑共用 Charge / ReleaseCharge，K 装剑、U 装弓、X 收起、L 疾步、Ctrl 翻滚。剑无目标时已有 Practice 路径。保留热栏与工具归属。 |
| [请求与回执](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp)、[专服准入](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) | 请求号、版本、角色、生命、目标、遭遇代次已校验，回执可重放。旧 Attack 请求被拒绝。回执缓存业务结果，动作校正取新帧。 |
| [动作组件](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp)、[即时命中](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHBeast.cpp) | Release 和 TickMelee 现调用 TryAttack，经 CanStrike、OnStrike 启动动作并立即 HitBy。A7 明确替换 [A0–A5](PLAN-animation.md) 中“普通攻击按原时点结算”约定。延迟命中时再调用旧 TryAttack 会重复起招或被自身互斥拒绝。 |
| [开发服双段练习](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingActions.cpp) | AdvanceSwing 已示范分段、跨帧、命中掩码和打断。其 Swing 绑定 Serial，Publish 会清掉 Swing，当前 Tick 又在 Swing 和 TickMelee 之间二选一。普通连击跨按压运行，必须独立保存。 |
| [训练兽](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingBeast.cpp)、[野怪](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Planet/GHWildBeast.cpp) | 训练兽默认召唤约 450 cm，Combat.TrainingRangeCm 为 1500 cm，还用于警戒、反击、贡献，Wildlife.PlayerReachCm 为 350 cm，还参与最近野怪选择。都不宜直接当拳头或剑刃长度。AGHBeast 根为场景组件，不能假设有可被武器 Sweep 命中的骨骼碰撞。 |
| [空手姿态](../GalaxyHaven/Source/GalaxyHavenClient/Private/Animation/GHCombatPose.cpp)、[持剑手臂](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHToolPose.cpp)、[动画清单](../GalaxyHaven/Scripts/animations.json) | 空手用 ClipTime 与 Library.Contact 对齐资源或程序回退。KnightSword 是右手 IK 和 Raise / Cut 曲线，读取 Trace.Phase，第二击反向。只改 Animation.StrikePeak 会漏掉剑。 |
| [敌人表现](../GalaxyHaven/Source/GalaxyHavenClient/Private/Combat/GHBeastView.cpp)、[箭](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHArrow.cpp) | 训练兽已有 MulticastStrike 与约 240 ms 回弹，野怪按血量差驱动约 220 ms 缩身。箭由专服弹道命中，ClientArrowHit 已触发准星与声音。玩家有受击叠加。必须逐条迁移，避免双响、双闪、重复后仰。 |

**模块边界**　直接使用 GameTools [战斗](modules/combat/README.md) 的 `collect_hit_slices`、`resolve_strike`、`resolve_contact` 和 [动作](modules/action/README.md) 的窗口与优先级规则。当前接口足够，A7 不改 GameTools 库、依赖锁或历史 docs。游戏参数、姿态、碰撞、网络和 AI 留在 GalaxyHaven。Gameplay 只放共享规则、数据及可在专服运行的裁决入口，Server 负责准入和野怪仿真，Client 负责本机表现和输入。禁止 Gameplay 引用 Client、Server 或图形资源。

## 3. 参考项目与转化方法

| 可查资料 | 采用的原则 | A7 的取舍 |
| --- | --- | --- |
| [PlayStation 开发者谈《战神》2018 的近战](https://blog.playstation.com/2022/10/04/game-developers-explain-what-makes-god-of-war-2018s-combat-tick/) | 动画、音色、相机共同传达重量，镜头太强会损失战场可读性 | 先对齐接触、反应和声音，镜头轻且可关闭，旁观者不跟震。 |
| [樱井政博讲《任天堂明星大乱斗》系列的八种命中停顿技巧](https://www.youtube.com/watch?v=tycbMSjDDLg) | 用短暂姿态停留突出接触和强弱 | 本项目按毫秒计算局部停留，兼顾 30/60/120 帧和持续移动。 |
| [Riot《VALORANT》命中判定与反馈](https://playvalorant.com/en-gb/news/dev/the-state-of-hit-registration/) | 玩家先看见动作，再收到服务器结果。延迟和移动会使原命中位置看起来错位 | 本地先给动作和破风，确认后才给实击。附着点随同一代目标移动，保留专服原点用于排错。首版不做射击式服务器回溯。 |
| [Epic Lyra 武器能力与伤害数字](https://dev.epicgames.com/documentation/unreal-engine/abilities-in-lyra-in-unreal-engine?lang=en-US)、[UE 复制顺序](https://dev.epicgames.com/documentation/unreal-engine/replicated-object-execution-order-in-unreal-engine?lang=en-US) | 分开目标确认、数值提交和表现。不同 Actor、属性与回调没有可依赖的全局到达顺序 | 复用现有动作组件和 GAS 属性，独立传递结果。不从生命差猜攻击者、段数或击杀。 |

下文数值均为本项目首轮调试建议，单位为毫秒、厘米和度。需按资产实际尺寸和双端录像标定。

## 4. A7.1　命中从哪一刻开始算

### 4.1 输入、起招、命中分开记录

保留 [近战输入规则](PLAN-melee-input.md) 的专服时钟、技能消耗、连段、闪避和按压快照。默认普攻三段 20 / 25 / 35，轻蓄、重击、满蓄仍共用 Heavy 动作与原攻击力曲线。`Tier` 由专服持时决定，不能用攻击力反推。有效按压不足 200 ms 为轻点，200 / 600 / 1200 ms 分档，3500 ms 起超时。实际参数取快照。

| 时刻 | 权威决策 | 玩家反馈与不变量 |
| --- | --- | --- |
| 按下 | 沿用目标授权，保存武器、生命、目标弱引用、代次、PressRules 和 A7 规则版本。持续按压不再次发起 | 空闲时立即给出按压反馈。收招期间保留上一击的 Instance、StartedMs、段数与待命中记录 |
| 松开 | 先核原编号、角色、目标、版本、装备与现有粗判。失败消费匹配按压。被动作阻止的轻点最多排一笔，复制其**原始**规则与目标，执行时重新准入 | 拒绝不启动权威挥击或伤害，已预测的起手淡出。排队只显示缓存。没有候选时延续现有空手提示或持剑 Practice，Practice 只可挥空 |
| 实际出手 | 新增 TryStartMelee，按当前动作计算下一段，按本次释放持时锁定威力。发布 Strike / Heavy，记录实例，至此生命、贡献、奖励均未改变 | 成功回执仅说明已起招或入队。起手、破风和轨迹可提前播放。连段、闪避时钟仍从实际出手算 |
| 有效窗口 | 只在专服推进有效切片并核对第 4.3 节。首个有效接触置已处理标记，计算且提交一次 | 发送确认，才出现撞击声、接触特效、顿帧、伤害与受击 |
| 窗口结束仍未命中 | 发送一次 Miss，记录最后失败原因。出手前已拒绝的不进入此流程 | 保留已经起动的动作、收招和可接段资格。无硬直、扣血、贡献、奖励、命中音或镜震 |
| 取消或代次变化 | 出手前沿用原取消。出手后获准闪避先处理切换左侧时间，再终止未命中的实例。死亡、失控、目标换代、装备失效直接废弃，不补算 | 已提交的伤害不回滚。旧取消、迟到释放、旧实例的表现均不能清掉下一招 |

**明确取舍**　开始前超出旧粗判范围、被墙挡住或目标无效，按原规则拒绝。粗判通过但剑尖够不到、面向不对、出手后目标退开，属于挥空。允许玩家在前摇中向前走进有效距离。首版挥空也能续段，避免网络回执决定下一次按键是否有效。不能借挥空无消耗地重置收招。新按压满轻蓄阈值仅清待发轻点，不清已出手的有效窗口。

### 4.2 建议代码和快照契约

在 `GalaxyHavenGameplay` 新增 `Public/Combat/GHMeleeContact.h`、`Private/Combat/GHMeleeContact.cpp`。由主代理在 [GHActions.h](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Action/GHActions.h) 中声明主入口，实际实现可放新 cpp。采用项目已有命名和 UHT 规则。以下是要交换的字段，允许同义合并，禁止整份调参表逐帧复制。

| 新增类型或字段 | 归属及最小内容 |
| --- | --- |
| `FGHMeleeRules` | 按下时与 FGHPressRules 同批读取。只存该武器的几何、各档时间窗、控制参数及 Melee 版本。排队复制，后一次按压不得覆盖旧缓存 |
| `FGHActionFrame` 扩展 | 普通近战增加 Weapon、Tier、有效窗口 BeginMs / EndMs、量化的出手方向与起始 Up，复用 Instance、OriginPress、StartedMs、DurationMs、Combo。非近战清零。客户端预测用同一构造函数，服务器帧优先 |
| `FGHActiveMelee` | 仅专服、每角色最多一个。Life、Instance、OriginPress、StartedMs、DurationMs、Weapon、Tier、Combo、Power、出手方向与起始 Up、Target 弱引用、Encounter、选定规则、ProgressMs、终态。不能再从下一次 PressRules 或当前 HeldMs 取旧招威力 |
| `FGHMeleeContact` | 纯查询结果，含是否接触、原因、空间点、法线、目标方向。几何计算与世界遮挡查询分开，便于固定时钟测试 |
| `FGHImpactEvent` | 第 5 节的轻量表现结果。不能用于写生命、发奖或触发下一次攻击 |

**改造顺序**

1. 拆 [GHBeast.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHBeast.cpp) 的 TryAttack。把起招准入、`Next` 与 `Publish` 移到动作组件。保留 AGHPlanetCharacter 上受限的内部提交函数，利用它对 AGHBeast 的友元权限调用 HitBy，外部不能传攻击力和目标绕过实例。清查并迁移 CanStrike、OnStrike、TryAttack 及直接调用的测试，废弃立即扣血的普通入口。Guard / MultiHit 用原 resolve_contact，普通兽类用一次 resolve_strike，禁止重复算伤。
2. 修改 `Release`、`TickMelee` 的直接和缓存执行分支。以已出手帧 `Instance` 绑定 Active，`Serial` 只表示帧更新。再次 Press、DropTap、取消后续按压、恢复等待中的 PressId 均可能改 Serial。恢复按压时只写按压专属字段，不能覆盖上一击的窗口、武器或 Tier。预测与实发使用同一来源编号。
3. 统一 `RefreshTickEnabled`，专服有 Swing、Active、PressId 或 QueuedId 任一即继续更新，客户端保留原闪避缓存 Tick。Publish、Clear、AdvanceSwing 收尾、超时与取消都调用它。不要让练习 Swing 的清空逻辑吞掉普通攻击。
4. 专服 Tick 先推进已在执行的攻击，再处理待发轻点。若同一帧 RPC 先于 Tick，实际换招前也要推进旧实例到当前时刻。统一入口防止递归进入 TickMelee 或重复结算。保留 `InterruptForEvade`、获准疾步与 `Clear` 的不同语义。禁止在 `Allows`、本地预测、动画 Notify 或模糊的“已到 Idle”判断中结算。
5. 按下面的语义测试。`collect_hit_slices` 采用 [左闭右开区间](modules/combat/include/gametools/combat/hit_window.hpp)。整个窗口被一帧跨过也要计算一次，禁止把每个毫秒当一帧补跑。

~~~text
AdvanceMelee(NowMs, Reason)
  若没有活跃实例或正在提交，返回
  校验控制权、存活、武器、实例、目标实体及代次。硬失效直接终止
  End = clamp(NowMs - StartedMs, ProgressMs, DurationMs)
  取 [ProgressMs, End) 与 [BeginMs, EndMs) 的交集，先更新 ProgressMs
  若有切片，以这次权威世界状态查询接触
    若可命中，复制必要上下文，在回调前封存实例并标记已处理
    读取当前生命，算实际伤害。成功才提交一次 HitBy 并发布事件，否则结束为 Cancelled
    若击败广播触发清理或新动作，不得再次写回旧实例
  若仍在等待且 End >= EndMs，结束为 Miss
  若仍在等待且 Reason 是已批准的闪避或换招，结束为 Cancelled
  刷新 Tick 开关
~~~

示例为窗口 `[90,145)`。进度 89→90 无交集，90→91 首次可命中，89→180 跨窗仍判一次，145→180 无机会。受阻切片不消耗命中位，窗口内下一次更新可重试。打断恰在 90 不命中。死亡和失控优先于补算。首版使用切片处理时的权威位置和障碍物，无法还原两次仿真间已离开的目标，记录长帧样本，不伪造历史位置。

**连段回归要点**　普攻 450 ms，前两击从 300 到不足 580 ms 接段，180 ms 起可闪避。蓄力攻击 650 ms，360 ms 起可闪避。以首击为 0，80 ms 缓存至 300 正好失效，81 ms 缓存至 301 可在 300 出手。首击在约 90 ms 后仍应命中。若提前轻点与新松手同一更新抢占窗口，保留先到者，最多再启动一招。被拒疾步、冷却中的翻滚保留按压。获准的翻滚、滑铲、疾步继续优先于同一步松键。

### 4.3 球面空间与武器接触

- 沿用已授权的一个目标，绝不在松键或执行缓存时自动切换。保留 `AGHWildBeast::Nearest` 对其他调用者的语义。只在近战按下前选择候选，先过滤旧范围和视线，优先正面野怪，按距离和稳定编号排序。没有正面野怪时优先本营地有效训练兽，再回退到原最近野怪。允许锁到背后目标，仍须在出手时朝向它。服务器独立复查目标、营地归属、生命和代次。无效方向、零向量、非有限值必须拒绝。保留箭的独立瞄准和弹道。
- 高度轴取角色位置减 `GH::Planet::HomeCenter` 的单位向量。出手时锁定专服控制朝向在切平面的投影，退化时取角色前向投影。出手后允许移动，随角色跨球面把方向转到新法线，再投影归一化。不能用全局 Z、客户端相机抖动、客户端提交的命中点或专服未加载的剑骨骼。
- 首版采用**前向扇区与目标代理球的近似判定**。原点为角色胶囊中心加沿 Up 的高度偏移，目标中心为兽的根位置。设水平距离 d、高差 h、代理半径 r。要求前向夹角不超过半角、`abs(h) <= HeightToleranceCm`、`d <= ReachCm + r`。这里 ReachCm 是原点到可触及表面的距离，半径只加一次。重叠时使用前向作为退化法线。候选点取球面朝向攻击者的最近点，法线从目标指向攻击者。第二击仅改变斩击轨迹与接触特效方向。
- 检查到目标中心及接触点的 `ECC_Visibility` 遮挡，忽略攻击者和目标自身，墙面同距优先。复用 HasSight 的世界、存活、视线约束，确保地表和已建墙参与查询。禁止靠关掉建筑碰撞让测试通过。高频路径仅查锁定目标，先做向量粗筛，再做视线检查，无逐帧全场扫描。
- 该方案给出近似接触点，不声称逐三角形剑刃碰撞。开发态叠画判定扇区、目标球、手骨或剑尖轨迹和实际接触点。代表动作若仍明显隔空命中，先标定几何与动作曲线，不能单纯增大半径。无法对齐时将该武器升级为离线采样的局部线段扫掠后再签收。

**训练位置迁移**　默认召唤距离和原有警戒、奖励、弓箭射程均保留。距兽 450 cm 先提示“靠近后出招”，加入距离不足反馈。原 MeleeInput、Actions、PoseMix、WeaponArt、BeastAI、WildCombat 等用例逐一检查。用实际移动键将操作端带到适当间距并对准，按专服位置或稳定的客户端观察确认站位。翻滚后重新接近，侧移用例确保释放时仍在扇区内。只有专服几何单测可直接布置固定坐标。禁止全局缩短召唤距离、删掉面向判断或给验收服放大武器。

## 5. A7.6　联机确认、去重与旧路径迁移

### 5.1 一次提交对应一条结果

新增 `Gameplay/Public/Combat/GHImpactEvent.h`（本文 Gameplay / Client / Server 分别简写对应的 GalaxyHaven 模块）。在已有复制组件 `UGHActions` 实现发布入口。出招用攻击玩家的组件，敌方反击用受击玩家的组件。发出者必须有权威，客户端只能消费结果。专服不加载表现类。

| 信息 | 约定 |
| --- | --- |
| 判定身份 | 普通招为玩家 Pawn、Life、Instance、Segment=0、目标 Actor 与 Encounter。MultiHit 用原段号和 HitMask。箭在生成时分配权威 ShotId，反击在一次出牙时分配 CounterId 并以受击者分开。不能只靠 Volley、帧 Serial、名字、数组下标或客户端请求号。 |
| 传输身份 | 发布组件所属 Pawn 加 Life 加单调递增 int64 EventSeq。只在首次封存结果时分配，两个通道共用同一值。角色换代清旧状态，不能在同一代重用。去重还要隔离 World。 |
| `FGHImpactEvent` | Life、EventSeq、SourceKind、Instance 或 ShotId / CounterId、OriginPress、Segment、另一方 Actor 的 UE 网络引用与 Encounter、Weapon、Tier、Combo、Surface、Outcome、Reason、Applied、Absorbed、bDowned、ServerMs、Point、Normal、目标局部偏移。反击时由 SourceKind 反推攻守方向。可复用已有枚举，点用 NetQuantize10，法线用 NetQuantizeNormal，未命中不传特效细节。 |
| 结果定义 | 沿用 Hit / Blocked / Parried / GuardBroken / Evaded，另分 Miss、Cancelled。Applied、Absorbed、bDowned 取结算结果，不能用 Power 或血条差替代。Blocked 有实际伤害仍显示实扣数值。Evaded、无敌免伤和无效请求绝不产生肉击音或红字。 |

**发布时序**　提交前保存身份、代次、接触点和结果，先锁定判定，再写入生命、贡献、死亡和防御状态。成功后用保存的上下文发布，不能重读可能已更换的当前招。未提交的失败只能记录失败原因。首次命中后即使还有切片、击败回调重入、旧请求重放也不再分配事件。Cancel 与 Miss 仅对应实际起过的普通招。队列过期、按压取消、无效请求沿用已有回执或动作帧，不创建虚假命中。

### 5.2 两条路由和本地消费

1. `FGHReceipt` 回答按压、释放、入队、拒绝，`FGHActionFrame` 回答实际姿态和时间。新增 `ClientImpact`（Client Reliable）让拥有者收到一次终态。新增 `MulticastImpact`（NetMulticast Unreliable）把有效接触发给相关观察者。无命中的普通终态只发拥有者。只在有实际结果时发，禁止逐帧 RPC。检查发布者 Pawn 的网络相关性，多播在接收端仍按可见性和距离裁剪，记录过远端实际网络开销。旁观者可漏看短特效，生命、死亡、AI 状态、位移仍走原复制。
2. Gameplay 提供本地委托，Client 按 World 建立一个路由器，随世界结束解绑。Multicast 跳过本地拥有者，专服无消费。即使角色归属刚切换，两条路径也经过同一个去重器。每个来源保留近 128 个事件号及有限生存期，支持未见过的早一号，不用“序号小于最大值全丢”。未解析引用短暂等待且有上限，若换代、失去相关性或超时就丢弃表现。拥有者的终态记录不依赖目标是否仍在屏幕。迟加入只看当前状态。
3. 起手预测以本地 Pawn、Life、OriginPress 关联，Motion、Combo 用于校核。先收到结果也可以识别这一击。权威实际 Instance 覆盖预测映射，禁止校正时再播相同破风。出手被拒就淡出预演，无法撤回已经听到的风声。旧招回执不得改变新招姿态或清空当前按压，确认也不得决定能否接段。
4. 年龄用 `UGHActions::Now() - ServerMs`，与服务器世界时间同源，轻微负值按零处理。新鲜且与当前实例相符才允许攻击者顿帧。晚到但仍可读时只播短音、数字和剩余受击，不倒带手臂。已换代或超过表现寿命只记遥测。命中点跟随同代目标的局部偏移，调试另画服务器原点。死亡可播一次终结反馈，复活后不能追播。
5. 不从 OnRep 血量或动作相位反推命中。网络事件不能再触发伤害、库存、仇恨、击退或奖励。调试记录生成、发送、接收、去重、过期、换代和实际各通道播放次数。路由入口对开发测试开放可控的丢弃、延迟、复制和乱序注入，Shipping 无注入功能。

### 5.3 逐条替换，禁止新旧同时播放

| 现有路径 | 迁移后唯一来源 |
| --- | --- |
| `AGHTrainingBeast::ApplyHit` 的 MulticastStrike(false)、`GHBeastView::OnStrike`、野怪按血差缩身 | 调用者在普通或练习结算后发布事件。保留血条和死亡复制，去掉同一受击的旧 Pulse 和血差触发。多段练习每个实际命中段各一次。 |
| `Retaliate` 的 MulticastStrike(true)、野怪咬击、`ReceiveCounterattack`、`GHCombatPose` 原受击检测 | 预警和出牙动作保留独立信号，不能提前播放受伤。玩家防御结算后发布实际结果，保留原训练 Report、体力与破防规则。姿态改为消费事件，不再按 Volley 和血差叠两次。格挡、精准防御和双段仍只在原练习条件下开放。 |
| `GHArrow.cpp` 的 HitByArrow → `ClientArrowHit` → ArrowFlash 和 BowSound(Hit) | 在原权威命中点发一次 Arrow 事件。拥有者继续见准星提示和原命中音，观察者仅听空间命中音。删除或改造旧 RPC 及订阅，发射与拉弓音不动。射空、碰墙、射手换代不报兽伤。保留箭道、StopAt、弹药、骑乘座位许可和原训练规则。 |
| 原拒绝提示与 Debug 日志 | 保留原业务错误。距离或角度导致的 Miss 在调试窗细分，正式 HUD 只给轻量距离提示，不弹服务器错误。 |

## 6. A7.2 / A7.3 / A7.5　把反馈落在接触帧

**共用一个表现计算入口。** 路由器把事件变成只读的反应强度、方向、年龄和可用通道。普通一二击为弱，第三击和轻蓄为中，重击、满蓄为强。箭、反击默认中，破防强，格挡与精准防御用专属音色和火花。终结沿用原强度加一次收尾，死亡姿态优先。纯吸收无红字。旁观者仅有空间音、敌人反应和接触效果，默认无他人飘字、镜震或全屏闪烁。

### 6.1 姿态、顿帧与镜头

- `SGHPlanetView` 已把 Heading 写入控制旋转，[GHPlanetMovement.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Planet/GHPlanetMovement.cpp) 在蓄力或瞄准时才优先面向控制方向。普通挥击时沿用现有角色移动预测，在出手至有效窗末按锁定切向控制表现朝向，不直接改胶囊位移。转镜时更新视图，不旋转既有攻击扇区。专门验证快速转身轻点、侧移和跨球面时两端看到的剑路。
- 在 [角色组装](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHExplorerSuit.cpp) 传递统一的近战表现相位。设 p 为权威有效窗起点除动作时长。空手将 `ClipTime` 的 Peak 设为 p，映射到 `Library.Contact`。持剑把 p 对齐 Raise / Cut 中实际测得的剑刃接触相位 q，切分为 [0,p] 到 [0,q] 和 [p,1] 到 [q,1] 两段单调映射。按第二击反向分别标定。`Animation.StrikePeak` 留作缺窗口时的视觉回退，不能移动服务端窗口。出手朝向锁定信息需供角色上身朝向和调试读取，避免转镜后剑和判定分离。
- 同一实例新鲜命中时，将当前上身出拳或持剑姿态短暂停留，受击方在初次形变处停留。用 VisualAge 推进局部采样，停留结束后在剩余收招内单调追到正常相位，剩余不足先缩短停留。**不改 Actor 时间倍率、世界时间、移动、下肢、网络 Tick、蓄力时钟、输入缓存或镜头控制。** 换招、翻滚、滑铲、死亡和切工具立即释放旧停留。沿用 `Animation.CorrectionMs` 做校正，不反向跳帧。
- 受击从接触方向推导局部后仰与侧偏，玩家沿用 `Animation.ReactMs / ReactWeight`。野怪表现壳单独偏移再回正，不能把根节点实际击退叠加两次。终结不覆盖死亡，短时连击取较强包络并限制最大角度。
- 镜头只给本地参与者短促、衰减到零的方向冲量，单位为度。首选最终渲染层修改，保持 `SGHPlanetView` 的基础相机、Heading、鼠标反投影、BowAim、放置射线和准星不变。若无法分离，先用局部屏幕边缘反馈并标明镜头项待验。开瞄、菜单、失焦、切世界立即复位。提供减弱、全关及独立音量选项，不能依赖开发版 F10 才能关闭镜震。

### 6.2 声音、特效与数字

| 通道 | 播放条件与落点 | 工程约束 |
| --- | --- | --- |
| 抬手、蓄力、破风 | 沿用按压提示，实际挥击跨过破风相位一次。缓存未出手不播。拳声短，剑风带尾音 | [GHArcherySound.cpp](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHArcherySound.cpp) 已有声音入口。保留 Audio.MeleeVolume 的蓄力含义，分开挥击和碰撞音量。 |
| 实击、格挡、破防 | 拳击低频短冲，剑击增加切入瞬态，软体与硬质两套，格挡清脆、破防有尾音。取权威材质或已知目标类别，无信息用通用音 | 本地与空间音按身份二选一。可先复用项目程序音方式，正式素材必须记录来源、许可、导入和打包路径。限同屏并发，优先本机，缺资源不得阻塞或假报播放成功。 |
| 剑轨和接触 | 用 [GHHandTool.cpp](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHHandTool.cpp) 当前右手挂点和剑模型局部轴标定剑根、剑尖。轨迹只在切入段采样，翻滚、卸装、跳帧和换招断带。拳用短冲击环，剑用定向碎光 | 接触效果只在确认点，法线退化时朝攻击者。优先复用现有绘制与对象池，无特效资产也有基础形状。不为此强制引入新插件。禁止每击同步加载或创建常驻 Tick Actor。 |
| 飘字 | 只显示 `Applied > 0` 的实际值，归属本机，跟随可见同代目标短暂上浮，遮挡、背面、过远、菜单隐藏。格挡用形状加短文字 | 多段错开，禁止合并不同来源的伤害。复用现有视图叠加入口，池满回收最旧低优先级项。关闭飘字仍有其他确认。 |

## 7. A7.4　敌人什么时候真的被打断

**训练兽固定位置，野怪接受服务端控制，玩家保持原移动规则。** 视觉后仰随每次有效命中播放。真实位移和硬直只来自专服许可的普通近战。训练兽不挪营地、不改警告与反击计时。弓箭保持原仇恨、追击、回巢和回血延迟。玩家受击仅沿用已有防御、破防和死亡流程。首版重击抬升是沿局部 Up 的短暂视觉弧线，不开放空中碰撞、浮空追击或击飞玩家。

| 命中 | 野怪普通状态 | 野怪已进入 Windup |
| --- | --- | --- |
| 第一、二击 | 短暂停步和小幅退让 | 只给受击反馈，保留预警、锁定者和出牙 |
| 第三击、轻蓄 | 中等硬直与击退 | 仅第三击可打断，轻蓄不可打断 |
| 重击、满蓄 | 强硬直与击退，可有视觉抬升 | 允许打断，停顿结束后重新追击，需要再次完整预警才能出牙 |
| 无实扣、受控中、保护期 | 不新增、续期或累计位移 | 不打断。短时间多人攻击按专服首次有效控制为准 |
| 致死、换代、回巢或失去地面支撑 | 立即清理待执行控制，优先原有死亡、复位与地形安全逻辑 | 不留下延迟咬击或复活后位移 |

**接入顺序**

1. 在 [GHWildBeast.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Planet/GHWildBeast.cpp) 原 CommitHit 完成后，仍在同一权威调用内以冻结的近战上下文申请一次控制。可增加仅供提交者调用的 `TryApplyMeleeReaction`，不通过 Client 委托或读取上一条全局事件。记录 Encounter、来源、起止时间、控制保护截止、局部切线推力、目标距离和已完成距离。保留原有仇恨规则。下次可控时刻为**本次结束加保护期**，对所有攻击者共享。时长为零时整档关闭控制。
2. 控制起点用实际结算时间。获准打断时立刻退出 Windup 并保留有效 Focus，取消此次咬击。已在本步提交的咬击不回滚。Recover 中受击不得提前结束原冷却。保持原 phase 含义或增加独立的复制控制截止时间，供远端隐藏已取消的预警。不能靠不可靠特效维持 AI 状态。
3. 在 [GHWildlife.cpp](../GalaxyHaven/Source/GalaxyHavenServer/Private/Planet/GHWildlife.cpp) 的 Simulate 中，在死亡、支撑检测、目标和活动半径检查后、攻击及行走前消费。`StepSeconds=0.1`，位移取从命中到现在的累计曲线差，首次更新已越过结束点也只补剩余位移一次。尚在硬直则跳过 AI 行动，结束后的首次更新恢复常规分支。明确记录受控期间实际跳过的更新数，100 ms 控制不保证每次都跳过一整步。
4. 将水平击退分为有限小步，每段沿地表切线行进并重新求 Up。复用 Step 的 Ground、Clear、活动范围和碰撞 Sweep，额外核查墙体及玩家占位。受阻只走到最后安全点，停止剩余推力，不绕墙、不强行传送。避免直接使用 Step 的转向副作用，受击后不能突然背对攻击者。保持原移动复制和 10 Hz 更新路径，客户端平滑表现壳，无客户端根位移。清理死亡、复位、重生和世界结束的残留。
5. 验收记录弱、中、强实际位移、实际停顿、打断结果、被阻原因以及双端误差。若短控制抖动，优先校准时长、曲线和表现插值，不整体提高所有野怪更新频率。

## 8. A7.7　F10 调参和定位问题

### 8.1 注册及生效规则

沿用 [GHParams.inl](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHParams.inl)，在末尾引入新增 `Debug/GHHitFeedbackParams.inl`。每个键独立一行 `GH_PARAM`，标识符唯一，中文标签、域、单位、默认、最小、最大、步长、整数标记和生效策略齐全。不得重排已有 ID，沿用 uint16 索引。统一用 `GH::Debug::Read` 或由同一表构造快照，未启用调试时也读同一默认值。不得另设一套 Debug 常量、独立网络面板或通用调参 RPC。

下表花括号内每项分别展开为一个键。相同顺序的多值一一对应。时间和计数取整数，比例、角度和音量用浮点。厘米以整数为首版步长。权威键域为 `Melee`，策略为“按下时”。规则变化只影响下一次成功按压，已按住、已入队和已经出手的招式仍用旧快照。

| 权威键 | 初始值 | 范围与步长 | 实际消费者 |
| --- | --- | --- | --- |
| `Melee.{Tap,Third,Light,Heavy,Full}ContactBeginMs` | 90 / 115 / 135 / 170 / 200 | 1–2000，1 ms | 窗口起点和复制姿态峰值 |
| `Melee.{Tap,Third,Light,Heavy,Full}ContactEndMs` | 145 / 170 / 210 / 250 / 300 | 2–3000，1 ms | 结束与跨帧切片 |
| `Melee.SwordOffsetMs` | 0 | −80–150，1 ms | 同时平移剑的起止点，延长前摇时同步上身曲线 |
| `Melee.{Fist,Sword}ReachCm` | 125 / 185 | 30–280，1 cm | 对表面触及距离 |
| `Melee.{Fist,Sword}HalfAngleDeg` | 38 / 55 | 5–85，1° | 切平面前向半角 |
| `Melee.{Training,Wild}RadiusCm` | 45 / 45 | 5–100，1 cm | 两类目标的代理半径 |
| `Melee.OriginHeightCm`、`Melee.HeightToleranceCm` | 0 / 100 | −100–100、10–220，1 cm | 角色攻击高度偏移和中心高差 |
| `Melee.{Weak,Mid,Strong}StaggerMs` | 100 / 220 / 400 | 0–800，10 ms | 野怪动作限制 |
| `Melee.{Weak,Mid,Strong}PushCm` | 10 / 40 / 120 | 0–180，1 cm | 野怪期望地表位移 |
| `Melee.ControlGuardMs`、`Melee.PushStepCm` | 650 / 15 | 100–3000，10 ms 和 5–30，1 cm | 全体攻击者共享保护期、单次安全步长 |

本机键用 `Presentation` 域，`Audio.` 键用 `Audio` 域，均为“本机”。本机表现预设不得改变服务端、其他客户端或命中查询。首版弱 / 中 / 强共享一份档位映射，按事件开始时读取，关闭镜震、降闪和关闭声音要能立即生效。

| 本机键 | 初始值 | 范围与步长 | 实际消费者 |
| --- | --- | --- | --- |
| `Feedback.{Weak,Mid,Strong}StopMs` | 35 / 60 / 100 | 0–130，5 ms | 上身顿帧，受击方可按 `Feedback.VictimStopScale` 乘 0.7，范围 0–1，步长 0.05 |
| `Feedback.{Weak,Mid,Strong}ShakeDeg` | 0.15 / 0.30 / 0.60 | 0–1.5，0.05° | 本机方向冲量 |
| `Feedback.{Weak,Mid,Strong}ShakeMs` | 80 / 120 / 200 | 0–300，5 ms | 镜头归零时长 |
| `Feedback.ShakeScale`、`Feedback.FlashScale` | 1 / 1 | 0–1，0.05 | 与玩家减弱设置相乘，零关闭 |
| `Feedback.Sword{Forward,Reverse}Peak` | 0.30 / 0.30 | 0.1–0.8，0.01 | 两种剑路校准相位 q，须经逐帧采样修正 |
| `Feedback.FlinchDeg`、`Feedback.LiftCm` | 12 / 12 | 0–30，1° 和 0–35，1 cm | 野怪受击最大角与重击抬升，最高点用 4t(1−t) |
| `Feedback.FreshMs`、`Feedback.ExpireMs` | 100 / 450 | 0–200、200–1000，10 ms | 允许停顿的事件年龄和迟到表现截止 |
| `Feedback.TrailMs`、`Feedback.BurstMs`、`Feedback.NumberMs` | 95 / 130 / 650 | 0–250、0–400、0–1500，5 ms | 剑轨、接触、飘字，零关闭 |
| `Feedback.EffectScale`、`Feedback.NumberRiseCm`、`Feedback.DrawRangeCm` | 1 / 45 / 2500 | 0–2，0.05 和 0–120、300–6000，1 cm | 接触尺寸、数字高度、可见距离 |
| `Audio.{Swing,Contact,Guard}Volume` | 0.35 / 0.70 / 0.60 | 0–1，0.01 | 破风、实击、格挡与破防 |
| `Audio.{Weak,Mid,Strong}HitPitch`、`Audio.HitVoices` | 1.1 / 1 / 0.85 和 8 | 0.5–2，0.01 和 1–24，1 路 | 撞击音高和最大并发 |

### 8.2 调参必须走完整链路

- [GHTrainingRules.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingRules.cpp) 当前 `GH::Melee::Validate` 按 First 是否在 LightMs 至 EvadePriority 判断。新增枚举位于末尾，必须改为按域或显式分组校验完整 Candidate。仅修改窗口终点、剑偏移或旧 StrikeMs 也要触发。拳与剑分别要求 `0 < Begin < End <= Duration`，普攻 End 不晚于 ComboOpenMs。保留旧连段、超时和优先级约束。允许闪避点早于命中，用于打断测试。拒绝非有限值、非法整数、重复 ID、跨域或跨策略、越权和旧版本，整批失败值及版本均不变。
- 本机要求 FreshMs < ExpireMs。默认档位按强度递增，允许设计师独立试调。保持 [GHDebugTuning.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Debug/GHDebugTuning.cpp) 单域单策略、每批最多 64 项。涉及缩短动作的预设必须连同对应窗口一起提交。更新原测试中极短的 StrikeMs 等合法样本，同时保留“只缩时长导致冲突”的拒绝样本。测试旧预设缺新键的默认补全和失效说明。
- 在 [GHDebugRelated.cpp](../GalaxyHaven/Source/GalaxyHavenClient/Private/Debug/GHDebugRelated.cpp) 关联时长、起止、闪避、连段和剑偏移。F10 显示各武器最终时间条、当前按压快照与下一次生效值。沿用现有编辑、应用、复原、A/B、录制与回放入口。`Animation.ReactMs`、`ReactWeight`、`CorrectionMs`、`Movement.ChargeScale` 等继续复用原键。
- 沿用 `GHDebugInspect.h / GHDebugInspect.cpp / SGHDebugInspect.cpp` 显示最近 32 次事件和选中一击的专服与客户端时间线。含请求号、Life、实例、目标代次、档位、规则版本、位置、角度、阻挡物、控制前后、实扣、表现次数、年龄与抑制原因。调试开启且选中时才取附加数据，限制频率与历史长度，禁止全服每帧同步轨迹。峰值与接触误差按源端和观察端分开看。
- [参数索引脚本](../GalaxyHaven/Tests/check_debug_catalog.py) 在通用 Melee 匹配之前识别新表，映射至第 10 节的新场景。生产消费者显式引用 `P::Id` 或 `EGHParam::Id`。生成并检查索引，新增键要实测“写入→生效→复原”，不接受只登记、有日志但体验不变。非授权客户端不能改权威项。关闭调试后仍能正常战斗，不注册开发测试注入或绘制。

## 9. 多 Agent 并行开发任务单

### 9.1 主代理先行

从 GameTools 与 GalaxyHaven 各自根目录核对第 2 节。GalaxyHaven 的 `dependencies.yaml` 与当前本地 GameTools 可能不一致，先确认构建实际拾取的 combat / action 头和库。按 [GalaxyHaven 开发约定](../GalaxyHaven/AGENTS.md) 开发专服联机版。先存一份原行为证据，至少有近战、弓箭、Debug、建造输入的通过或失败记录。记录现有失败，禁止顺手修复无关问题。

**主代理独占共享入口**　所有已有 Public 头、A7 共用事件和参数定义、模块依赖、`GHParams.inl`、`SGHPlanetView.cpp`、调试总入口、`Tests/verify_journey.py`、索引脚本与生成文件、README。先声明并接通可编译的 `TryStartMelee / AdvanceMelee / PublishImpact / TryApplyMeleeReaction`、Client 路由订阅接口和测试夹具。给出字段、时钟、角色归属、取消原因、日志格式和写入白名单。按批次启用有实际消费者的参数，避免中间提交满是未使用的键。子代理需扩展公共接口时交给主代理合并，不争写同一文件。

### 9.2 并行批次

同一行可独立执行。每轮最多三个工作代理，复用已完成的代理。主代理负责串行合并、编译、端口、UE 实例、公共修改和失败归因。共用工作树用文件独占，另开工作树时须包含第 2 节近战基线。Agent 不自行清理、提交、重建共享产物或启动整套联机。下表文件为各模块 Private 下的职责范围，跨批次移交前确认前一位已结束写入。

| 批次与前置 | 工作代理一 | 工作代理二 | 工作代理三 | 主代理合并门槛 |
| --- | --- | --- | --- | --- |
| 一，A7.0 完成 | **判定**，A7.1。Gameplay 的 GHActions.cpp、GHBeast.cpp、GHTrainingActions.cpp、新增 GHMeleeContact.cpp 和固定时钟测试 | **联机**，A7.6。新增 Gameplay 的 GHImpactEvent.cpp 实现组件 RPC，Client 的 GHImpactRouter 与去重测试。先用可注入结果验证两路 | **操作测试**，A7.7。Client/Tests 的接近与瞄准助手、MeleeInput、MeleeCancel、HitFeedbackNetworkTest。列出其他旧测试的站位依赖 | 先并判定再并联机。主代理接空手首拳、训练兽旧表现切换和计数，迁移 GHTrainingTest、GHWildFightTest。真实输入有一次命中和一次挥空，双端无重复才放行 |
| 二，首击跑通 | **动作**，A7.2。Client 的 GHCombatPose、GHExplorerSuit、GHToolPose、新增局部停留与镜头代码，姿态测试 | **敌人**，A7.4。Gameplay 的 GHWildBeast.cpp、Server 的 GHWildlife.cpp、Client 的 GHBeastView.cpp、HitControl 测试 | **声音**，A7.3。Client 的 GHArcherySound 及新增 GHImpactAudio，资产清单和混音测试 | 主代理接训练兽反击、练习、箭和旧 RPC 的切换，确定每种命中的唯一播放端，联调三段、三档蓄力及剑路 |
| 三，事件字段稳定 | **特效**，A7.5。Client 的 GHHandTool、独立 GHImpactEffects / GHImpactNumbers、表现池测试 | **调试**，A7.7。GHTrainingRules.cpp、GHDebugTuning.cpp、GHDebugRelated.cpp、监控私有实现与 HitDebug 测试 | **联机回归**，A7.6 / A7.7。HitRace、晚加入与故障注入测试，更新剩余 Client/Tests 站位和事件断言 | 主代理将各局部绘制接到视图，接入参数目录、脚本、权限、缺资源路径。跑第 10 节矩阵 |
| 四，主代理收尾 | 只读审查权威、重复结算、移动边界 | 只读审查表现、可关闭性、资源与性能 | 只读复核日志、视频、回归覆盖和未验项 | 只修 A7 缺陷，重跑受影响组合，更新游戏 README 和第 11 节记录 |

**可复用的代理指令**

~~~text
执行 PLAN-hit-feedback.md 第 9 节第【批次】批【职责】，按对应章节及主代理已合并的接口实施。在约定文件内补成功、拒绝、临界值和失败后状态不变测试。读现有工作树，保留本地改动。需要写公共文件时发给主代理准确的接口差异、调用点和测试注册说明。返回改动清单、消费者与参数、实跑命令及输出、未跑原因、合并依赖和可能回归点。不要把未执行或仅用注入验证的路径描述为真人实测。
~~~

每批保持可独立审查的差异。出现双扣、重复奖励、弱网错代或输入污染时停在本批，按 EventSeq 和 Instance 定位。撤回时只撤该批自己的差异，事件生产与旧消费者切换成对处理，不能同时启用两套结算。不要回退整个工作树、重排 UI 或更改建筑规则。

## 10. 验收流程与命令

### 10.1 固定时钟与真实操作分层

| 新增场景 | 实现与通过条件 |
| --- | --- |
| `ContactServer` | 注册专服自动化组。按 199 / 200 / 599 / 600 / 1199 / 1200 / 3499 / 3500 ms 检查档位和超时，验证第 4 节窗口、跨帧、同帧换招、重复 RPC、过期、装备换代、回调重入。对距离、角度、高差分别测边界、内外 1 单位，球面不同纬度与遮挡。测同档不同目标、两人同时击杀只结算一次死亡。失败不得改血、库存、贡献、威胁与奖励。 |
| `HitFeedback` | 驱动端和观察端各有记录。按真实地表输入链靠近、转向、空手、剑、点按、预输入、蓄力、移动出招、挥空、前摇离开或走进范围。两端对齐同一来源、段数与实扣，操作者有私有确认，观察者无镜震。再交换角色。 |
| `HitControl` | 打野怪，弱击不打断预警，第三击与重击按资格打断。两人交替打、墙边、坡面、领地边界、地表变化、死亡和新一代。检查控制间隔、未穿墙、无翻身瞬移、保护期可还手。训练兽原地反击不受影响。 |
| `HitRace` | 相同事件重放、序号 n+1 先到、帧晚于结果、回执晚于下一招、两路重复进入、观察端丢事件、离开相关区再返回、角色与兽换代、断线重连、真正晚加入。错代零播放，漏掉短表现不补扣、不补播，后续合法事件可见。 |
| `HitDebug` | 用既有调参通道测试甲可写、乙拒绝，非法窗口和陈旧版本整批失败。甲按下后改窗口与距离，旧招和旧队列不变，新招生效。甲调本机镜头、停顿、音量、数字，乙和服务端都不变。校验 A/B、复原、回放与晚加入的权威值。 |

**必须迁移的已有测试**　[GHTrainingTest.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingTest.cpp) 和 [GHWildFightTest.cpp](../GalaxyHaven/Source/GalaxyHavenServer/Private/Tests/GHWildFightTest.cpp) 存在 TryAttack 直调，改用合法按压序列和受控时钟推进，保留伪造威力、墙、冷却与奖励拒绝用例。旧攻击 RPC 仍应失败。遍查 `TryAttack`、`ChargeTraining`、`ReleaseCharge` 和一切假定松手立刻减血的断言。

[近战操作测试](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/MeleeInputNetworkTest.cpp) 现有“等 HP=75 再等 0.30 秒”的步骤会额外吃掉接触延时。改按出招帧 StartedMs、OriginPress 和实际连招窗口驱动下一次按键，单独等待权威结果。使用 [ArcheryInput.h](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/ArcheryInput.h) 的 Slate 键鼠路径及真实焦点、捕获、移动和装备。测试布置可以准备营地，不得绕过输入直接调用攻击函数。保留第三击收招中按住、Shift+D 侧移、满蓄提示与速度限制。`MeleeCancel` 保留超时、工具切换、失焦、按住不自启和同帧冲突。复用现有测试超时并打印最后一击状态，禁止无限等候。

### 10.2 三端人工实战清单

种子 2026，一个专服和两个独立图形客户端。甲、乙先核对世界、落点、碰撞就绪、输入焦点与实际绑定。打开声音，甲开 F10，乙保持默认。至少一轮由人实际操作键鼠并看两端画面，另一轮用自动化复测。**脚本投递 Slate 事件、空渲染、无声运行和人工试玩要分别记录。**

1. **距离和动作**　J 打开营地，接狩猎任务并召唤训练兽，关闭面板，X 空手并锁定环视。召唤处先挥空，再用 W 靠近并对准，轻点左键。以初值测试约 200 cm 水平距离，拳应空，K 装剑应中。复测背身、转镜、前摇后撤、墙前、斜坡。范围测试用新目标或记录前后血量。先排除更近野怪抢候选。
2. **连招和满蓄**　对 120 血的新训练兽，实际点三次，第二次提前输入，第三击收招开始按住，满蓄再松。无其他攻击时权威轨迹为 `120→100→75→40→0`，末击威力 60 只显示 40。另一轮两轻点后满蓄为 `120→100→75→15`。精确 800 ms 的固定时钟样本剩 25，真人按压按服务器实测持时算。确认挥空不激怒，不增加任务贡献。
3. **取消与切换**　按住左键分别测试 Ctrl、L、左键抬起同帧冲突，滑铲、切镐、切热栏、开关背包、切出窗口、打开 F10、超时再松开。观察下一次点击能正常起手。另在实际命中后立即翻滚，确认控制不粘住。测试连续点按、移动中转向，禁止血条已降而手仍在蓄力。
4. **实战和联机**　甲引野怪，乙从侧面攻击。观察受击方向、可打断与不可打断预警、反击命中及翻滚避开。两人同时打最后一击，核对一次击败、有效参与者各一次个人奖励，野怪保持无营地奖励。旁观或晚加入不可获得历史收益。两端交换操作者，做一次弓箭步射和许可座位骑射，核对准星、命中音、弹药、下车取消。开发服另测 Guard 与 MultiHit。
5. **盲听及 A/B**　固定相同武器、站位和网络，一轮关闭反馈，一轮开启。分别回看近景和正常游戏镜头。记录能否分清空挥、实击、第三击、满蓄、格挡，强击后能否看清下一次预警。每轮至少十次随机混合挥空与实击，盲听分类目标 ≥8/10，记录样本数及误认。关闭镜震和降闪后仍可判断命中。人体不适、镜头飘移、音爆、长时间遮挡均需修复或调低默认值。

### 10.3 构建、联机与性能

以下命令从 **GalaxyHaven 根目录**运行。先用现有场景留基线，改动后重跑。`verify_journey.py` 当前自动化带 `-nosound`，声音签收必须另用有声会话。检查 [脚本](../GalaxyHaven/Tests/verify_journey.py) 的场景表、日志匹配、开发服开关、图形模式和超时，不能只搜测试结束字符串。

~~~powershell
python Tests/check_layout.py
python Tests/check_debug_isolation.py
python Tests/test_animation_catalog.py
python Tests/test_debug_replay.py
python Tests/check_debug_catalog.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Scripts/workspace.py build client
python Scripts/workspace.py build server
python Tests/verify_journey.py Server TrainingServer WildServer DebugServer
python Tests/verify_journey.py Actions MeleeInput MeleeCancel PoseMix WeaponArt BeastAI FightAndLoot Guard MultiHit WildCombat
python Tests/verify_journey.py Archery ArcheryInput ArcheryInterrupt ArcheryParty ArcheryQuiver WildArchery Mount
python Tests/verify_journey.py DebugCatalog DebugAnimation DebugDisabled Hotbar PlacementInput WorkPose ProductionPose
python Scripts/workspace.py run multiplayer --seed 2026 --debug-window
~~~

以下为**新增场景注册后**的命令。在参数表改变后先执行索引生成再做上面的无参数校验。扩展测试脚本时显式处理新场景的专服分组、调试票据、真实图形客户端、日志与截图。`HitDebug` 走现有授权路径，真实晚加入复用已有延迟启动方式。`GH_POSE_FRAMES=1` 需将新场景加入采帧名单。用独立终端设置，结束后关闭该终端。

~~~powershell
python Tests/check_debug_catalog.py --write
python Tests/check_debug_catalog.py
python Tests/verify_journey.py ContactServer HitDebug HitRace
$env:GH_POSE_FRAMES = "1"
python Tests/verify_journey.py HitFeedback HitControl MeleeInput MeleeCancel --max-fps 30
python Tests/verify_journey.py HitFeedback HitControl MeleeInput MeleeCancel --max-fps 60
python Tests/verify_journey.py HitFeedback HitControl MeleeInput MeleeCancel --max-fps 120
python Tests/verify_journey.py HitFeedback HitControl HitRace MeleeInput --max-fps 60 --lag-ms 30 --variance-ms 10
python Tests/verify_journey.py HitFeedback HitRace MeleeCancel --max-fps 60 --lag-ms 80 --variance-ms 20
~~~

- **网络计量**　lag-ms 分别加在专服和客户端发包端，不能当作 RTT。检查三份日志并实测 RTT、抖动和实际 FPS。按每次打击记录输入、本地起手、权威启动、权威接触、拥有者接收、观察者接收及首个表现帧。跨端用同步时间估算并标明误差，本机处理耗时用单调时钟。脚本当前没有丢包参数。先做确定性的重复、重排、丢弃测试，再用开发环境可验证的包模拟做 2% 丢包复测，记录实际开启证据。无法实测则单列未验，不能用事件注入冒充网络丢包。
- **时间目标**　默认网络下输入到本地起手、确认到第一帧可见反馈各不超过一次本机更新，接触判定在首个合格的专服更新完成。逐帧测拳或剑最接近目标时刻和窗口起点，站定正面标定样本误差目标 ≤1 个显示帧，记录手或剑尖到目标表面的实际距离。高延迟分列确认等待与播放开销，过期不倒播。120 FPS 达不到须报告实测上限。禁止为达标修改网络时钟。
- **性能目标**　同机同种子、相同双端攻击脚本，关闭截帧与详细日志，预热 10 秒再采样 60 秒，重复三轮。记录机器、分辨率和每秒有效命中数。分别测无战斗、连续打击、F10 监控。比较基线与新增 CPU 中位数、P95、帧耗时峰值、分配、活跃特效、音频路数、每击字节和每秒 RPC。首轮预算为 60 FPS 下客户端反馈新增游戏线程 P95 ≤0.5 ms，专服双人近战 P95 ≤0.2 ms。空闲无新增轮询 RPC，池和缓存不持续增长。未测不得填零，超预算附热点与处理结论。

## 11. 签收与交付模板

| 门槛 | 必须附上的证据 | 当前状态 |
| --- | --- | --- |
| 基线与构建 | 两仓实际版本、未提交依赖、UE 版本、四个构建目标、目录和参数校验返回值 | 待实施 |
| 命中与控制 | 固定时钟报告、按实例的生命变化、击退轨迹、遮挡、控制保护与奖励断言 | 待实施 |
| 真实玩家 | 双端有声录像、关键帧、实际按键和站位、盲听与减弱反馈记录，含至少一次人工试玩 | 待实施 |
| 联机一致性 | 每种帧率、延迟及丢包条件下三端日志，去重、错代、晚加入与漏表现统计 | 待实施 |
| F10 和回归 | 调参前后快照、回放与复原、无权限拒绝、正常模式、近战及 A6.5、生产、建造输入回归 | 待实施 |
| 性能与交付 | 三轮原始指标、资产许可与打包验证、改动清单、剩余风险和可复测命令 | 待实施 |

记录放在 GalaxyHaven 的测试会话目录 `Saved/Logs/`，交付报告引用实测路径并说明任何未执行项。日志清除调试票据等敏感值，不提交生成缓存、原始大录像或无关差异。更新 GalaxyHaven README 中训练距离、玩法、按键、F10 与测试说明。签收前逐个核对工作树，保留建造和界面并行改动。**出现重复结算、隔墙伤害、错误归属、重生后旧反馈、输入冻结或奖励重复时不得通过。** 自动化通过、人工确认、受环境限制和后续建议分栏陈述。
