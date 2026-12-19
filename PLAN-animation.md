# GalaxyHaven 角色动作、场景混合与手感调试

**后续任务**　[A7 战斗打击感与命中反馈系统](PLAN-hit-feedback.md) 承接近战输入、弓箭和骑射，规定普通近战从松手即时扣血迁移到接触窗口的实施步骤与双端验收标准。

> 多 Agent 开发任务书 · v1.1 · 实施与验收记录见第 9 节。以 GameTools `022e3bd` 和 GalaxyHaven `8316cf6` 为检查基线。文档留在 GameTools，代码、资源准备、调试与联机验收在平级 [GalaxyHaven](../GalaxyHaven/README.md) 完成。

**首版要跑通的一段体验**　甲沿球面跑动，空手连续三击，蓄力中翻滚取消。换镐挖地，拾起积木，搬到目标处放下。到营地采木、采矿，在锯木厂开工后离开打野怪，机器继续加工，回来领取一次。乙能看到甲在做什么。甲在 F10 窗口缩短收手、调整握持或切换 A/B，乙的表现参数和服务端结算保持原值。

**交付范围**　A0–A5 覆盖已有联机玩法、实装素材与缺资源路径，包含移动中出招、工具握持、搬运衔接、工单机器反馈和调试验收。A6 在机械独轮车上开放经座位许可的长弓，其他骑乘限制保持不变。步射和骑射复用现有动画蓝图与骨骼处理入口。

## 1. 可直接交给 Codex 的指令

~~~text
执行 GameTools/PLAN-animation.md，完成 A0–A5 的开发、联调、回归和第 9 节回填。A6 仅在另行指定时执行。
你是主 Agent，先读两仓库 AGENTS.md、README、目标模块和当前代码，检查 git status 与基线差异。
先锁定 A0 的数据契约和文件归属，再按第 7 节调用最多三名子 Agent 并行开发。主 Agent 统一集成并负责共享文件、UE 构建和专服双端。
按第 9 节第一个未通过的阶段续做。不要停在方案、接口或样例。遇到素材缺失，完成并测试相应替代路径，保留素材实测待办，继续独立任务。
所有手感数值通过第 5 节规定的配置和调试入口读取。保持现有玩法与权限，动画不得结算业务。只做联机版。
不覆盖用户改动，不修改引擎、依赖锁或历史 docs，不提交第三方包、生成缓存或密钥，不自动提交或推送。
交付时列出文件、启动与复现方法、每组实测结果、性能数据、日志路径、未验证项及接续点。
~~~

## 2. 仓库现状和可用素材

### 已有实现

| 入口 | 当前行为 | 本次接入点 |
| --- | --- | --- |
| [动作规则](modules/action/README.md)与[战斗规则](modules/combat/README.md) | 负责准入、缓存、时间窗、伤害等纯 C++20 计算 | 不往 GameTools 加骨骼、UE 类型、游戏配置或联机接口 |
| [GHActions](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp) 与 [GHTrainingActions](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingActions.cpp) | 普攻、蓄力、预测校正、训练用举盾和双段攻击已有规则 | 提供同一时刻的可见状态与启动快照。野怪和训练兽保留各自的目标与回执 |
| [GHCharacterMesh](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Planet/GHCharacterMesh.h) → [GHExplorerSuit](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHExplorerSuit.cpp) | Quinn 的 `ABP_Unarmed` 输出基础姿态，`AdjustPose` 回调处理骑乘、移动、工作、装备和拳击。骑乘提前返回，出拳逻辑对其他非空闲动作覆盖过宽 | 保留一次绑定，改成先确定每层由谁写，再采样。举盾、双段和交互不走通用出拳 |
| [GHWorkPose](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHWorkPose.cpp)、[GHToolPose](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHToolPose.cpp) 和 [GHEquipment](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Planet/GHEquipment.cpp) | 已能分上身采样、调整手和工具。`Apply` 返回 false 时搬运或手势可能已经改过骨骼 | 用明确的层覆盖信息替代单个布尔值。工具、地形、营地资源分别处理 |
| [GHJourneyService](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) 与 [GHJourney](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) | 营地指令、即时合成、个人工单、回执去重已有专服流程 | 从成功提交点发短手势，持续加工从设施状态恢复，保留个人工单隐私 |

### 素材按证据分级

| 状态 | 本机资源或来源，候选路径相对 `../data/` | 用法与限制 |
| --- | --- | --- |
| 当前工作树可见且代码已接入 | `SKM_Quinn_Simple`、`ABP_Unarmed`，`Anims/Construction/GH_{Mine,Pickup,Carry,Place,Roll}` | 依次用于挥镐、低位双手拾取、持物、放下、翻滚。手势不等于砍树或打铁 |
| 有可复现脚本 | [prepare_work_animations.py](../GalaxyHaven/Scripts/prepare_work_animations.py) 从 `TheImmersiveTemplate` 准备上述五段 | Windows 设置 `UE_ROOT` 后在游戏根目录运行 `python Scripts/prepare_work_animations.py`。本地生成目录受忽略，新工作树要重新准备 |
| 候选，待 UE 读取 | `BasicMultiplayerMeleeComb/Content/CombatMagicAnims/Demo/Mannequins/Anims/Unarmed/Attack/` 下的 `MM_Attack_01/02/03`、`MM_ChargedAttack` | 逐段检查左右手、接续帧、朝向、武器依赖和根位移。`BS_Jog_Blocking` 仅作防御混合参考 |
| 候选，留给 A6 | `MooresRPGTemplate/Content/MRPGT/Animation/AnimationSequences/Human/Ranged/` 的 `Anim_Draw_Bow`、`Anim_Load_Arrow`、`Anim_Bow_Hold_Aim_Up`、`Anim_Release_Arrow`、`Anim_Sheathe_Bow`，`HorseStarterKit` 的 `Mount_Left_Horse`、`UE5_Run_Rider_4_Right` | 文件名覆盖拉弓至收弓，尚未验证可以骑乘组合播放。马背姿态不能直接套到独轮车。Lyra 的步枪瞄准偏移只参考分层方式 |
| 尚缺验证 | 护臂防御、双段、空手受击、采木、锯切和制作的专用序列 | 首版用程序格挡、两次短挥、收手和设施运转反馈。没有合适动作时保留基础姿态和已有界面反馈 |

**A1 资源交付**　在 `Scripts/` 新增动作清单和准备入口，复用五段工作的临时工程流程。清单每行记录语义名、来源包、资产类型、原骨架、目标骨架、重定向方式、播放区间、接触点、遮罩、循环、输出路径与替代策略。只读取本机授权资源。先用 UE 枚举真实类型和依赖，区分 Sequence、Montage、BlendSpace、Additive。只有已验证的普通序列进入现有 `GetBonePose` 采样器，其他类型先明确转换或标为不可用。

在隔离工程按现有 30 fps 方案验证 Quinn 骨链和参考姿态，骨名相同仍需查骨轴和比例。沿用现有根位移 0.01 cm、时长误差 0.02 s 的检查，保留翻滚骨盆处理。逐段记录首尾跳变、手部接触帧、足滑与依赖检查。提供仅检查模式、单段失败原因和重复运行结果。清单与脚本纳入版本管理，禁止把模板工程和本地生成包带入提交。出招缺片只降级该招，基础模型或蓝图缺失则报告环境阻断。

**清单如何落到运行时。** 以 `Work.Mine.Pickaxe` 为例，来源是 `A_Gathering`，目标是 `/Game/Characters/Mannequins/Anims/Construction/GH_Mine`，遮罩为上身，播放一次，缺片走程序挥镐。准备脚本从唯一清单导出 Client 可编译的只读映射，校验模式检查同步。映射只含语义名、游戏内软路径和采样元数据，禁止把模板路径带入运行时。没有本地模板也能构建客户端。接触点未经测量时留空，先用线性相位，不编造帧号。A1 验收至少核对一次烘焙后资源和一次无可选包启动。

## 3. 从业务状态到最终姿态

### 3.1 模块与首批接口

保持 [GalaxyHaven 开发约定](../GalaxyHaven/AGENTS.md)。`GalaxyHavenServer` 校验并提交，`GalaxyHavenGameplay` 保存双端共享的事实，不依赖客户端、服务端专属模块或动画包。`GalaxyHavenClient` 在 `Private/Animation/` 完成选择、采样、混合和观测。新增类型名为建议名，A0 按现有命名确认后统一通知各 Agent。

| 数据 | 生产者与消费者 | 最小契约 |
| --- | --- | --- |
| `FGHActionView` | `UGHActions` 只读查询 → Client | 在同一次 `Now()` 下基于 `Effective(Visible(), Time)` 提取生命代次、动作实例、动作、段数、起点、持续时间、按压年龄、有效窗口、预测来源和帧版本。保留已有 `Current`、`HeldMs` 等调用语义 |
| `FGHWorkCue` | 专服提交 → 共享角色组件 → 相关客户端 | 仅含生命代次、递增序号、通用手势类型、服务端起点，必要时带可见目标位置。不得携带私人工单、物品或余额。已走 `ShowGesture` 的事件只发一次 |
| `FGHPoseInput` | Client 在游戏线程汇总 → 姿态选择函数 | 上述视图、移动速度、蹲伏、空中、穿越、骑乘及座位、重力方向、工具与使用相位、搬运、短手势、已确认反馈、资源可用位、参数快照 |
| `FGHPosePlan` | 纯选择函数 → 唯一的应用入口 | 基础姿态、全身覆盖、上身动作、附加反馈、左右手目标、各层权重与相位、资源或程序分支、互斥及降级原因。相同输入与上帧状态得到相同输出 |
| `FGHPoseTrace` | 最终应用后 → 本机调试监控 | 记录实际采样结果、相位差、手部误差与纠正原因。关闭订阅后不生成采样历史，不反向驱动玩法 |

**动作实例不能直接等同于 `FGHActionFrame::Serial`。** 续按或入队也可能发布帧。A0 保持帧版本用于排序，为真正起招的帧保存独立的启动标识，按下和排队更新只沿用原标识。预测用角色、生命代次、来源按压或请求号关联权威起招，按压释放后不能靠已清空的 `PressId` 猜测。训练、非按压和连续同招也要能区分。重复确认只修相位，拒绝或改招撤掉旧层。音效和接触提示按实例及段内事件去重。

- 按住时由 `Effective` 推导的蓄力姿态按当前按压号跟踪。上一击尚未结束时只记录按压年龄，收招后从实际年龄衔接。跨档和预测确认沿用同一个抬手过程，松开获准出招才切到攻击实例。
- 普通攻击按原时点结算。出招被专服接受或缓存实际执行时已有伤害判定，挥拳接触点只调画面。不要等待动画通知、移动攻击窗口或重复扣血。想改成接触帧判伤需另立规则任务。
- 训练动作的 `FGHTrainingSnapshot` 有详细窗口，当前公开帧中的持续时间和闪避起点无法还原两次命中。把该次招架截止或双段起止作为训练动作启动数据随同一实例同步。普通招式不依赖这组值。不要用最新调参值重算正在播放的旧招。
- 已开始的动作按服务端时间定位。`Phase = clamp((NowMs - StartedMs) / DurationMs, 0, 1)`，持续时间非正直接结束。短手势抵达时扣除延迟，过期、旧代次或旧序号即丢弃。低帧率跨过多个点按区间检查，每点至多一次。晚加入只恢复持续状态，不补播历史命中和拾取。
- 保留工具 `FGHHandState`、搬运的 `COND_SimulatedOnly` 与本机预览，沿用 `OnRep_State` 对时。成功专属的声音、掉落和产物反馈只认确认结果。失焦、换装、换乘、失去控制、销毁或重生时按各自业务状态清掉失效的预测、计时和手部目标。拒绝一条指令不清空其他仍有效的动作。

### 3.2 每帧只合成一次

1. **选基础层。** 从 `ABP_Unarmed` 的行走、跑动、蹲伏等姿态开始。沿用 [GHMountPose](../GalaxyHaven/Source/GalaxyHavenClient/Private/Mount/GHMountPose.cpp) 的座位求解。把原来的直接返回改为明确占用骨盆、腿和所需手部。翻滚、滑铲沿用移动组件的起止，动作不推动胶囊，不写根运动。
2. **确定覆盖范围。** 先按第 4 节选唯一的全身和上身来源。上身从 `spine_01` 向下遍历子骨，手指随手，根骨始终排除。静止拾取和放置可少量带腿，蹲伏、腾空或移动时退回基础腿部。相邻连招从上一帧姿态交叉淡入，切换时同一层的覆盖权重总和不超过 1。
3. **采样与修正。** 缓存源姿态，按父子顺序在局部空间混合平移和旋转，再恢复组件空间。只有经验证的增量动画或程序增量可叠加。受击幅度受限，禁止把整段全身动画当增量。目标朝向投影到当地重力切面，投影退化时沿用最后有效前向，禁止假定世界 Z 永远向上。
4. **对齐手和道具。** 先解躯干和主手，由主手定位工具，再用工具握点解副手，座位或目标不可达时限制伸展并平滑减权。禁止两手和道具相互递归定位。工具 IK 只能操作获准的手，出拳、翻滚、收起工具后清除残留。最后输出实际姿态和可选诊断。
5. **接入与开销。** `FExplorerSuit::Dress` 仍是单一绑定点，禁止额外 Tick、AnimBP 或 Montage 同时改同一批骨骼。游戏线程先准备只读输入，避免在求值线程访问 World 或 UI。按网格与骨架缓存索引、遮罩和缓冲区，换模型或 LOD 时校验并重建，资源由可追踪的引用持有。预载或异步加载，热路径禁止同步读包、逐帧查骨名、堆分配和逐帧 RPC。缺片时本次使用替代动作，下一实例再切换。

## 4. 场景规则与动作衔接

**先问玩法是否允许，再分配骨骼。** 沿用 `UGHActions::Allows`、移动、坐骑和交互各自的现有门禁。下表只解决多个可见状态同帧出现时的表现。优先顺序为失效或倒地、合法的全身动作、当前战斗、正在使用的工具、短手势、持续搬运、基础移动。不得为播手势新增硬直、自动取消权威操作或在动画结束时重发输入。

| 场景 | 播放与混合 | 打断、冲突和缺片 |
| --- | --- | --- |
| 走跑中轻点、连续三击 | 腿随移动，上身按 `Combo` 选三段。默认每段 450 ms，前两段接续窗 `[300,580)` ms，缓存 220 ms | 450 ms 后收招但仍可接段。缓存未执行不提前换招。无片沿用第二段换手、第三段加转体的程序拳 |
| 按住、重击、疾步 | 上一击收招后抬手，按原起点跨 200、600、1200 ms 档，3500 ms 取消。松开后按实际招式衔接，疾步位移归移动系统 | 不因跨档重新起手。超时、开背包或获准闪避时清掉蓄力。与野怪、训练兽共用角色动作，不更改锁定目标 |
| 训练举盾、双段和受击 | 训练专用。默认防御 600 ms，前 100 ms 为招架。双段 300 ms，按 `[100,160)`、`[240,280)` ms 两次摆臂，180 ms 起可按规则闪避 | 分支穷举，未识别动作保持基础层。格挡、招架、破防、硬直和倒地只响应已有的确认结果。缺少结果时不推断成功。取消后不播后续段 |
| 翻滚、滑铲、骑乘 | 翻滚全身覆盖，滑铲保留已有穿越姿态。骑乘锁座位，当前不开放攻击和工具 | 翻滚缺片走程序翻滚。下车或退出穿越按最新状态重选，不补播被压掉的手势 |
| 挥镐、铲土、钻孔、积木枪 | 沿用 `StartUse`，四种表现周期分别为 0.70、0.84、0.94、0.38 s。镐用 `GH_Mine`，其余保留专用工具姿态 | 保留连用门槛和积木枪回弹。挥镐片缺失用程序挥动。施工冷却和命中距离不取动画片长 |
| 拾取、搬运、放置 | `Pickup → Carry → Place`，持物为持续态，放下手势临时覆盖搬运。静止带腿，速度由 5 到 85 cm/s 时腿部权重衰减 | 沿用 [拾取](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHItemExchange.cpp) 和[建造](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Building/GHBuildRequest.cpp) 成功路径。枪械使用和手势不抢同一只手。缺片保持移动与道具状态 |

### 采集和生产的业务时序

营地 `EGHAction::Mine` 是一次资源请求，地形挥镐是工具操作。两者不能互相触发。首版保留现有 J 面板、距离、碰撞、材料与背包规则。使用下表处理 [Decide](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) 中首次成功的事务。

| 指令或状态 | 玩家与设施表现 | 服务端和失败路径 |
| --- | --- | --- |
| `Harvest` 采木、`Mine` 采矿 | 面向可见资源点做一次收取。空手用拾取上身片或短收手，确实持镐且对准矿点才用挥镐变体 | 提交背包和营地余量后发一次。两人抢最后一份只有成功者播放。过期版本、资源不足、包满均无成功反馈 |
| `Craft` 即时制作、`BuildMill` 建厂 | 制作用双手短合拢，允许离开营地时不强转角色朝向。建厂成功用放置手势 | 保留即时合成。建厂生成后若提交失败并回滚，不得残留手势或设施特效 |
| `Start` 开工 | 人物只做一次操作手势。工单运行期间在实际加工设施循环运转，玩家可离开、切工具或战斗 | 扣料和计时器成功后开始。按本单 `OrderDurationMs`、截止时间和实际设施关联，禁止把玩家锁到结束 |
| `FinishOrder`、设施失效、`Collect` | 完工停机，本人界面提示可领。领取成功才伸手。退款沿用领回手势并由本人界面区别原料或成品 | 完工不等于入包。设施坍塌按原逻辑改领回地点和结果。未完成、重复领取、包满均不播成功，允许按原规则重试 |

- 在 `J = Next` 后的首次成功路径发送通用手势。沿用现有不可靠多播语义，扩展带时标和去重标识的版本，原拾取、放置逐一迁移，避免双发。`ServerAct` 缓存的最近 32 条回执重放不能重发手势。手势被战斗遮住或丢包时无需补偿结算。
- 设施运转是持续态。专服按有效加工中的工单维护每个设施的关联集合，键含操作者会话和工单标识，内部去重。对外只复制是否运转和本轮起点，首单开始、末单结束才更新。断连、停机、销毁和重建时按实际工单生命周期重算，禁止一名玩家完成就停掉其他人的机器。
- 远端和晚加入从设施状态恢复循环相位，个人配方、材料、进度与奖励仍仅本人可见。沿用 `AGHFieldStation::RefreshDisplay` 通知 [GHCampView](../GalaxyHaven/Source/GalaxyHavenClient/Private/Journey/GHCampView.cpp)。客户端设施目前关闭 Tick，优先给独立指示部件设置材质起点和周期，状态切换时更新即可，不要逐帧重建营地网格。多名操作者共享营地时也必须验证。

## 5. 接入已有调试系统

### 5.1 先复用现有参数

以 [PLAN-debug-tools.md](PLAN-debug-tools.md)、[当前参数清单](../GalaxyHaven/Tests/debug_parameter_catalog.json)和实际消费代码为准。检查基线含 186 项。下列名称已经存在，表内同一前缀后的字段各自构成完整稳定键。

| 领域或前缀 | 现有稳定键或字段 | 谁能改，何时生效 |
| --- | --- | --- |
| `Animation` | `StrikeReach` 默认 1 倍，`EvadeBlend` 默认 0.22 | 本机。当前对应程序出拳和程序闪避。实装序列分支要显示参数是否适用，不能用它们改打击距离或无敌窗 |
| `Melee` | `LightMs`、`HeavyMs`、`FullMs`、`TimeoutMs`、`StrikeMs`、`BufferMs`、`ComboOpenMs`、`ComboCloseMs`、`StrikeEvadeMs`、`HeavyDurationMs`、`HeavyEvadeMs` | 有权限的首端申请，服务端按下时取快照。按住和进入缓存的输入保留原版本 |
| `Combat.Guard`、`Combat.MultiHit` | 防御的 `DurationMs`、`ParryMs`，双段的 `DurationMs`、`FirstStartMs`、`FirstEndMs`、`SecondStartMs`、`SecondEndMs` | 服务端下一招生效。角色动画读取这次招式的实际时间窗 |
| `Harvest`、`Crafting`、`Terrain` | `Harvest.WoodYield`、`Harvest.MetalYield`、`Harvest.ResourceCooldownMs`、`Crafting.OrderDurationMs`、`Terrain.CooldownMs` | 分别在下次采集、下次开工、下次施工生效。已开工的 3000 ms 默认工单不因改值而提前结束 |

### 5.2 首版新增参数清单

下表共 **17 个本机参数**，键统一加 `Animation.`，领域 `Presentation`，策略精确写 `本机`。以[动画参数表](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHAnimationParams.inl)为准。`ms` 和 `cm/s` 使用整数，其余使用浮点。每个世界从 [GH::Debug::Read](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHDebug.h) 取值。时间、相位曲线在进入相应动作时冻结，权重和速度可在播放中调整。窗口标出手势、出拳和防御的本次与下次设置，本机策略不增加网络时机枚举。

| 键后缀 | 默认 | 范围 / 步长 | 消费与观察点 |
| --- | ---: | --- | --- |
| `StrikeBlendMs` | 55 | 0–180 / 5 ms | 起拳和接段交叉淡入，限制到本招有效时长内 |
| `StrikePeak` | 0.22 | 0.05–0.65 / 0.01 | 挥拳伸展峰值对应的归一化相位，序列按接触点分段映射 |
| `GuardRaiseMs` | 65 | 0–200 / 5 ms | 举臂到位，招架有效时不晚于该次招架截止 |
| `ReactWeight` | 0.35 | 0–1 / 0.05 | 确认受击后胸肩增量幅度，不参与打断 |
| `ReactMs` | 240 | 50–600 / 10 ms | 每次确认受击时保存一次回弹时长，与网络纠偏独立 |
| `CorrectionMs` | 80 | 0–200 / 5 ms | 同招预测纠偏的视觉过渡上限。拒绝时立即停掉事件 |
| `WorkBlendIn` | 0.12 | 0–0.4 / 0.01 | 挥镐、拾放手势混入占比 |
| `MineBlendOut` | 0.18 | 0–0.5 / 0.01 | 挥镐回收占比 |
| `MineRate` | 1.13 | 0.6–1.6 / 0.01 | 镐片采样进度倍率，不改变工具门槛 |
| `PickupMs` | 920 | 250–1800 / 10 ms | 拾取和收取手势时长 |
| `PlaceMs` | 650 | 200–1500 / 10 ms | 放下、建厂手势时长 |
| `CarrySpeed` | 6 | 1–15 / 0.5 每秒 | 搬运混入与退出速度 |
| `LegFadeStart`、`LegFadeEnd` | 5、85 | 0–150、1–400 / 1 cm/s | 静止拾放带腿，随速度衰减。要求开始值小于结束值 |
| `ToolIKWeight` | 1 | 0–1 / 0.05 | 副手对握点的修正权重 |
| `OperateMs` | 550 | 150–1500 / 10 ms | 合成、开工短手势时长，与生产耗时独立 |
| `StationLoopMs` | 1000 | 250–4000 / 50 ms | 设施视觉周期，下一轮运转采用，禁止推算工单完成 |

**参数归属。** 每个默认值只保存一次。已有片段的接触帧、骨名、局部握点、左右手、循环区间和每片独有的淡出比例归动作清单。现有工具时长、连续使用门槛、枪械回弹和同一手势节流涉及双端状态选择，先保持 `GHEquipment` 的统一语义，不允许用本机旋钮改变。后续若开放它们，单独做共享参数和每次使用快照。新增可反复调整的手感数值必须同时落注册表、消费点、校验和回归，禁止在各个姿态分支再拷贝一套默认常量。

### 5.3 具体改动顺序

1. 在 `GalaxyHavenGameplay/Public/Debug/GHAnimationParams.inl` 定义新项，在 [GHParams.inl](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHParams.inl) 末尾追加 include，保留原有序号。`GH_PARAM` 每项单行 11 字段，标签不含逗号。预设和记录用稳定键。示例供实现时照填。

   ~~~cpp
   GH_PARAM(AnimPickupMs, TEXT("Animation.PickupMs"), TEXT("拾取动作时长"), TEXT("Presentation"), TEXT("ms"), 920, 250, 1800, 10, true, TEXT("本机"))
   ~~~
2. 复用 `UGHDebugComponent::Submit` 和 [GHDebugTuning](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Debug/GHDebugTuning.cpp)。同一领域且同一生效策略才组批，按领域版本检查，在完整候选值上验证 `LegFadeStart < LegFadeEnd`。预览与实际应用规则相同，拒绝非法值、重复项、非有限值和过期版本，失败整组不落地。复位取基线。固定相位区间、极短时长和零混入必须有定义，禁止除零。
3. 现有 [专服授权](../GalaxyHaven/Source/GalaxyHavenServer/Private/Debug/GHDebugAuthority.cpp)、F10、控制台、预设、可选 Web、录制和回放沿用同一入口。本机参数不进入共享快照、增量和服务端写请求。不得另开端口、改 CDO、用平行 CVar 绕过校验。普通启动、Shipping 和 Test 读注册默认值，游戏表现不依赖调试窗口。
4. 在 [关联参数](../GalaxyHaven/Source/GalaxyHavenClient/Private/Debug/GHDebugRelated.cpp) 按战斗、施工、采集生产列出关联键。在[监控采样](../GalaxyHaven/Source/GalaxyHavenClient/Private/Debug/Inspect/GHDebugMetrics.cpp) 复用 `Motion / ActionSerial / Life / Phase`，按本地选中角色补充实例、段数、权威或预测、片名、降级原因、混合权重、手部误差和纠偏量。曲线标出接段、可闪避、双段有效区间。只在订阅时采样，离开监控页或关窗即停，不上传骨骼数据。
5. 生产代码用显式 `EGHParam::AnimPickupMs` 等读取，便于 [清单检查](../GalaxyHaven/Tests/check_debug_catalog.py) 找到消费者。新增动画项在清单生成器中按稳定键关联 `DebugAnimation`，其他 `Presentation` 项保留 `DebugLocal`。主 Agent 在消费者和测试入口合并后运行 `python Tests/check_debug_catalog.py --write`，检查差异，禁止手改生成 JSON。

### 5.4 现场调手感

在 GalaxyHaven 根目录运行 `python Scripts/workspace.py run multiplayer --seed 2026 --debug-window`，或打开[启动调参联调.bat](../GalaxyHaven/启动调参联调.bat)。首端有共享参数写权限，第二端用 F10 查看并调整自己的表现。收藏后游戏获得焦点时用 F6 / F7 微调，保存两套值后用 F8 切换。

| 实验 | 操作 | 预期 |
| --- | --- | --- |
| 现有程序拳 A/B | 甲在控制台执行 `gh.Debug.Set Animation.StrikeReach=0.8`，再执行 `gh.Debug.Set Animation.StrikeReach=reset` | 甲看到拳幅变化，乙保持本机值。同一目标和规则下伤害一致 |
| 新版拾放 A/B | A 存默认值，B 执行 `gh.Debug.Set Animation.PickupMs=720 Animation.PlaceMs=500 Animation.CarrySpeed=8` 后保存 | 连做拾取、起步、转身、放下，记录手部误差和动作结束时刻。切换不使当前片跳帧或复制物品 |
| 规则快照 | 由测试脚本在首端按住期间保持游戏焦点并提交 `gh.Debug.Set Melee.ComboOpenMs=260 Melee.ComboCloseMs=540`。另开一单后执行 `gh.Debug.Set Crafting.OrderDurationMs=5000` | 旧按压、缓存和工单保持原窗口。下次按压或开工使用新值，乙无权写共享参数。实验后各组复位 |
| 错误与回放 | 提交 `gh.Debug.Set Animation.LegFadeStart=100 Animation.LegFadeEnd=80`。另用 `--debug-record` 录制一次有效调整，再在新会话用 `--debug-replay <记录路径>` | 错误组不改值和版本。相同构建、种子和基线下只重放已确认调参，首处分歧停止。角色操作另由测试脚本复现 |

## 6. A6 · 步射和骑射

**首版预留的能力**是基础移动或座位、独立上身、双手目标和本地重力方向。A5 用合成输入验证“座位固定 + 上身瞄准”的骨骼隔离，同时确认正式骑乘仍拒绝攻击。不要为未来功能提前注册没有消费者的参数或暴露不可用的装备。

| 顺序 | 解锁条件与实施范围 | 通过条件 |
| --- | --- | --- |
| A6.1 步射 | 先确认弓、箭、持弓、拉弦、瞄准保持、松弦和收弓资源。重构 `EGHHeldItem` 与背包工具索引的连续映射，显式区分武器和施工工具 | 原四种工具取物正确。站立、走动、蹲伏瞄准时下身独立，主手握弓、副手贴弦，换装、失焦、翻滚能取消 |
| A6.2 联机发射 | 明确按下、保持、释放、取消和请求编号。专服复核装备、弹药、蓄力、方向、遮挡与可用状态，按选定弹道结算。瞄准方向复用已同步数据，确需补充时量化并限频 | 释放重发只扣一支箭，只生成一次有效射击。预测遭拒能回收表现。将伤害、射速、弹速与纯视觉的瞄准阻尼、手部偏移分开调 |
| A6.3 骑乘射击 | 先在指定座位声明是否允许放开双手、允许的武器和转身范围。用座位前向与当地重力求相对偏航、俯仰。服务器复核可射扇区和下车竞态 | 只有获准座位与武器组合能开弓。越界、转弯、落座、强制下车、坐骑销毁、死亡和迟到释放均有双端用例。未配置座位继续拒绝 |

## 7. 多 Agent 派工与合并顺序

主 Agent 先冻结第 3 节的字段、单位、生命周期和函数签名，提交给各分支的输入样本至少含三连击第二段、按住未松、举盾、挥镐、搬运、开工、被拒绝和换代。每批最多三个工作 Agent，主 Agent 负责集成。表内路径相对 GalaxyHaven，Client、Gameplay、Server 分别指 `Source/GalaxyHavenClient`、`Source/GalaxyHavenGameplay`、`Source/GalaxyHavenServer`。

| 阶段与负责人 | 依赖、独占文件与任务 | 交回主 Agent 的结果 |
| --- | --- | --- |
| A0 主 Agent | 先读当前实现，记录未改造双端基线。独占 `Gameplay/Public/Action/GHActions.h`、`Gameplay/Private/Action/GHActions.cpp`、`GHTrainingActions.cpp`、`Client/Private/Planet/GHExplorerSuit.*` 和新 `Animation/GHPoseTypes.h`、`GHPoseResolver.*`。定义只读视图、实例、训练快照、互斥选择和接口 | 旧路径仍可运行。无画面的输入表测试通过，按压不重启动作。公布契约和派工清单后再开第一批 |
| 第一批 A1 资源 Agent | 依赖 A0。独占 `Scripts/prepare_*animations.py`、新增清单、资源检查测试和 `Client/Private/Animation/GHAnimLibrary.*`。按第 2 节检查与准备 | 逐段给出可用性、计时点、缺片路径和复现命令。用虚拟可用位让其他人独立测试 |
| 第一批 A2 战斗 Agent | 依赖 A0。独占 `Client/Private/Animation/GHCombatPose.*` 和独立 `GHCombatPoseTest.cpp`。从原实现读行为，按第 4 节实现程序分支、片段采样与受击 | 提供战斗层函数、参数消费点、训练窗口与预测校正测试。由主 Agent 删除被替代的旧出拳分支 |
| 第一批 A3 生产 Agent | 依赖 A0。独占 `Gameplay/{Public,Private}/Journey/GHJourney.*`、`Server/Private/Journey/GHJourneyService.*`、`Gameplay/{Public,Private}/Planet/GHEquipment.*`、`Client/Private/Journey/GHCampView.*` 和生产测试 | 通用手势、设施持续态、成功和重放测试，复用 `AGHFieldStation` 的客户端显示入口。把需改的其他调用点列表交主 Agent |
| 第二批 A4a 工作动作 Agent | 合入 A1、A3 后。独占 `Client/Private/Planet/GHWorkPose.*`、`GHToolPose.cpp`、`GHHandTool.cpp`、`Client/Private/Mount/GHMountPose.cpp` 和工作姿态测试 | 工作、搬运、骑乘分层，工具修正和短手势消费。提供握点误差、缺片与冲突测试 |
| 第二批 A4b 调试 Agent | 合入 A0–A3 后。独占 `Gameplay/Private/Debug/GHDebugTuning.cpp`、`Client/Private/Debug/` 与新调试测试。按第 5 节接校验、关联和观测 | 预览与应用一致，开关监控、权限、预设、回放和非法批次用例可复现 |
| 第二批 A4c 验收 Agent | 依赖 A0–A3 的接口。只新增 `Client/Private/Tests/GHPoseNetworkTest.cpp`、独立自动化夹具和测试数据，不改运行器 | 交付第 8 节新增场景、角色分工、完成标识、超时、所需启动参数及负例。不得依赖人工按键判定通过 |
| A5 主 Agent | 合并两批。独占 `GHParams.inl`、新 `GHAnimationParams.inl`、公共调试头、模块构建文件、`Tests/verify_journey.py`、清单生成器与 JSON、README 和本文 | 注册用例，接通唯一回调，清理旧写入，串行完成第 8 节并回填。未通过的分项保留可复现说明 |

**防止并行冲突。** A0 主 Agent 先给出参数 ID 和动作清单的只读接口，定义与消费在同一次集成中落地。公共头变更先由主 Agent 合并，再通知依赖方。`GHExplorerSuit`、拾放调用点与注册文件只有主 Agent 可改。子 Agent 不在同一工作树并发运行 UBT、资源烘焙、生成清单或启动同端口专服。每人交回改动清单、接口假设、实际跑过的命令、失败证据和待接线项。未分配文件先交主 Agent 协调。

**两次集成检查。** 第一批合入后，主 Agent 先接通走跑三连击、一次挥镐和一次开工，验证乙端能收到新实例和设施状态。第二批合入后再接全部手势和监控，复测同一条路线。每批先编译再启动联调。若某个分支被素材阻塞，按相同语义名使用程序实现，保留该片的未验证标记。

**分批回退。** 单片失败只撤下该清单条目。某层出现重复写入时先停用新层并恢复原调用，不能保留两套写入。共享帧格式若变更，客户端与专服同批构建和回退。表现故障不得回滚已成功的采集、扣料或伤害。

## 8. 联机验收与交付证据

### 仓库现有命令

在 GalaxyHaven 根目录执行，先核对 `UE_ROOT` 和平级 GameTools。先做基线，合入后复验。构建编辑器后再按第 2 节准备本地动作。普通启动和调试启动都要覆盖。

~~~powershell
python Tests/check_layout.py
python Tests/check_debug_catalog.py
python Tests/check_debug_isolation.py
python Tests/test_debug_replay.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Scripts/workspace.py build server
python Scripts/workspace.py build client
python Tests/verify_journey.py Server TrainingServer Guard MultiHit Actions FightAndLoot
python Tests/verify_journey.py WildServer Wildlife WildCombat BeastAI Mount Traversal
python Tests/verify_journey.py Terrain HarvestRace Mill CraftAndWear TransactionReplay
python Tests/verify_journey.py DebugServer DebugLocal DebugPreset DebugDisabled DebugAuthority DebugRace DebugLateJoin
python Tests/verify_journey.py DebugCombat DebugDomains DebugReplay DebugCatalog DebugInspect
python Tests/verify_journey.py Actions HarvestRace Mill --max-fps 60 --lag-ms 50 --variance-ms 10
~~~

### A5 接入的用例

[verify_journey.py](../GalaxyHaven/Tests/verify_journey.py) 已注册 [WorkPose 和 ToolPose](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/GalaxyMapTest.cpp) 及以下新场景。调试用例走现有调试握手，训练用例沿用训练启动参数。`DebugAnimationJoin` 等首端开工后才启动第二端。

~~~powershell
python Tests/verify_journey.py WorkPose ToolPose PoseMix PoseFallback ProductionPose DebugAnimation DebugAnimationJoin
python Tests/verify_journey.py PoseMix ProductionPose DebugAnimation --max-fps 60 --lag-ms 50 --variance-ms 10
~~~

| 场景 | 输入与边界 | 必须留下的证据 |
| --- | --- | --- |
| `PoseMix` | 供给可控时钟检查 199/200、599/600、1199/1200、3499/3500 ms，连段 299/300/449/450/579/580 ms。补测缓存续按、跨两个有效窗、拒绝、闪避打断、骑乘限制、球面两侧和重生 | 每次真实起招一个实例，确认不重复，过期不残留。两端按同一服务端时刻对齐，校正结束后相位误差不超过一帧。零重复伤害和音效 |
| `WorkPose / ToolPose / PoseFallback` | 有片、强制缺一片、缺工作片、骨链缺失、换装中断、搬运转放置、移动中使用。缺片用注入的可用位，禁止删除本地资源 | 实拍甲乙视角与逐层轨迹。缺片路径无崩溃、根位移或错误出拳。默认权重、可达目标和稳定持握时副手到握点误差目标 ≤ 3 cm |
| `ProductionPose` | 两人抢采、版本过期、满包、即时合成、同设施并发、开工离开、晚加入、工单中改时长、地基坍塌、退款和重复领取 | 比对专服与双端资源余量、库存版本、工单、设施循环和手势计数。失败业务状态不变。乙看不到甲的私人工单。模拟丢失短手势不会丢失产物 |
| `DebugAnimation` | 本机修改、无权写共享、非法范围、过期版本、预览、复位、预设、回放、关闭窗口和普通启动 | 消费值与面板相符，本机值不跨客户端。未启用工具无调试 RPC，关闭监控无采样。回放不产生角色输入 |

**测量方法。** 专服和两个独立图形客户端使用同一种子、相同构建配置与固定路线。记下模型、LOD、帧率、机器和网络条件。预热 10 s 后分别采 60 s 的空闲、连续战斗、施工与工具窗监控，对比改造前后的游戏线程耗时、每角色姿态处理 P50/P95、分配次数、RPC 次数和字节数。首版目标是关闭监控时姿态热路径新增堆分配与逐帧 RPC 均为零，单角色姿态 P95 增量 ≤ 0.20 ms。超出时定位到具体层并复测。实测范围、对照条件和限制见第 9.2 节。

## 9. 实施与验收记录

GalaxyHaven 动作系统提交为 `a02a97b`。建造功能由其他提交独立维护。

实现基于 GalaxyHaven `8316cf6` 的本地工作树。GameTools 只维护本任务书。联调使用 UE 5.9、Win64 Development、种子 2026、一个专服和两个独立图形客户端（D3D11 离屏，1000 × 720，最高 60 fps）。构建时工作树同时包含 H2 建造改动，测试结果反映当时的集成版本。

| 阶段 | 交付与证据 |
| --- | --- |
| A0 | [动作帧与快照](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Action/GHActions.h)区分帧版本、起招序号和来源按压。训练防御和双段窗口随实例同步。[选择器](../GalaxyHaven/Source/GalaxyHavenClient/Private/Animation/GHPoseResolver.cpp)只决定表现层。`GalaxyHaven.Animation.Resolver` 通过 |
| A1 | [准备脚本](../GalaxyHaven/Scripts/prepare_work_animations.py)、[清单](../GalaxyHaven/Scripts/animations.json)和[采样库](../GalaxyHaven/Source/GalaxyHavenClient/Private/Animation/GHAnimLibrary.cpp)已接入。隔离 UE 工程逐段检查 9 个普通序列，8 段进入运行时，采样根位移为 0。见 `Saved/Logs/GHAnimationBake.json`。换工作树按游戏 README 重新准备本机资源 |
| A2 | [战斗姿态](../GalaxyHaven/Source/GalaxyHavenClient/Private/Animation/GHCombatPose.cpp)覆盖连招、蓄力、疾步、举盾、双段与受击，未新增任何判伤通知。三连击实测来源号在两端均为 7、9、11。首击预测序号 3、确认序号 4，来源匹配后连续播放。第三段原片右脚抬高至 157.49 cm，属于踢技，排除出上身清单，沿用程序第三拳 |
| A3 | [首次成功提交](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp)发送无私人数据的手势，装备状态同步已失效的手势序号。[设施](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp)按会话和工单聚合，只广播运转起点。`ProductionPose` 双端抢采一胜一负，开工、领料、重放、共享运转与合成通过 |
| A4a | [单一回调](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHExplorerSuit.cpp)合成移动、[工作层](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHWorkPose.cpp)、战斗和[工具握持](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHToolPose.cpp)。`Mount` 在已落座姿态副本上向左右两个方向瞄准。双端的手部移动，根、骨盆和双腿不动，正式操作仍禁用骑乘攻击和工具。`WorkPose` 甲乙分别通过本机和远端检查，`ToolPose` 四工具通过。`PoseFallback` 在有片与禁用全部可选片两端测得稳定钻孔副手误差均为 0.000 cm（日志精度），未对其他姿态外推 |
| A4b | 17 项本机参数已入表。F10 可看[动作窗口、片段、当前值与手部诊断](../GalaxyHaven/Source/GalaxyHavenClient/Private/Debug/Inspect/GHDebugMetrics.cpp)。`DebugAnimation` 第二轮开工时两端手势分别为 1.300 s、1.000 s，运转速度分别为 205.71°/s、360°/s。已开工订单不受后改参数影响 |
| A4c | [生产和调参场景](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/GHPoseNetworkTest.cpp)、[缺片注入](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/GHPoseFallbackTest.cpp)与[连段观测](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/JourneyNetworkTest.cpp)已注册。`DebugAnimationJoin` 等开工后才启动第二进程，两端运转起点均为 16.324411 s（延迟复测），观察者没有收到个人工单 |
| A5 | 见下方验证清单和性能记录 |
| A6 | GalaxyHaven 在 `d54dfad` 已有武器与显式背包映射上接入步射、箭袋、专服弹道和独轮车骑射。见第 9.3 节 |

**复现中发现并修正的问题**

- 未改造的 `WorkPose` 中，观察端进入自动化时拾取已结束。现用两端装备与收起钻机的复制确认彼此就绪，再扔出木材。仍检查手部实际位置、背包和放置结果。
- 战斗层首测在时钟跳帧时纠偏未按时结束。改用两次实际采样间的动作时间差消耗预算。保留原断言，`CombatPose`、`Resolver`、`Tuning` 三项编辑器单测均通过，见 `Saved/Logs/a5-link-unit.log`。
- 首轮 50 ± 10 ms 延迟下的 `ProductionPose` 失败。两个开工请求相差约 3.48 s，超过第一单 3 s 的时长。用例也改为等待双端就绪，保留并发期间不得停机的断言。延迟和正常网络复测都通过。
- 在同机编译、并发跑多套联机和双端截图的一轮，`PoseMix` 第一拳开始后约 440 ms 才完成截图，续招窗口已过，最终在第 8 步超时。记录见 `animation-final-actors.txt`。保留原始时序断言，将计时与录图分开，`animation-final-timing.txt` 和 `animation-final-frames.txt` 均双端通过。性能采样和截图宜分批执行。
- 联调期间其他目标构建时，UE 启动的平台检查可能等待同一编译锁而超时。可在测试终端临时设置 `$env:GH_TEST_MULTIPROCESS='1'` 后运行第 8 节指令。此项只给测试进程传入 `-Multiprocess`，不改游戏启动默认值。

### 9.1 验证清单

以下文件均在本机 GalaxyHaven 的 `Saved/Logs/`，构建产物、原始日志、截图和本机烘焙的资源不随代码提交。复现入口见[游戏 README](../GalaxyHaven/README.md)和第 8 节。联机运行器按场景名去重共 36 项，含专服单测、双端场景和调参桥接用例。

| 验证项 | 实测结果 | 日志或复现入口 |
| --- | --- | --- |
| 布局、隔离、回放、资源清单 | 12、7、7、3 项全部通过。207 项调参均有静态引用。已通过 Web 调试窗口检查 | 第 8 节静态命令，另跑 `python Tests/test_animation_catalog.py`、`python Scripts/prepare_work_animations.py --check`、`python Tests/verify_debug_web.py` |
| 构建、安装与 UE 自动化 | tools、Editor、Server、Client 构建通过。GameTools 67 项和游戏独立测试 4 项通过。编辑器动画测试 3 项通过，专服含 `Server.ProductionPose` 的并发、断开和地基失效测试通过 | `a5-server.txt`、`a5-client.txt`、`a5-final-Editor.txt`、`a5-final-Client.txt`、`a5-link-unit.log`、`P01-Server-xu_3skkl/Server.log` |
| 核心动作 | `PoseMix PoseFallback ProductionPose DebugAnimation WorkPose ToolPose Actions DebugAnimationJoin` 通过。正常网络另复测开工、拾放和连段 | `animation-batch3.txt`、`animation-confirmed.txt` |
| 既有玩法 | `Server TrainingServer WildServer DebugServer Guard MultiHit FightAndLoot WildCombat Terrain Mount Traversal BeastAI Wildlife HarvestRace Mill CraftAndWear TransactionReplay` 通过 | `animation-regression2.txt` |
| 调试工具 | `DebugLocal DebugPreset DebugDisabled DebugAuthority DebugRace DebugLateJoin DebugCombat DebugDomains DebugInspect DebugReplay DebugCatalog` 通过。回放 4 笔调参，核对 207/207 项参数 | `animation-debug1.txt`、`animation-debug2.txt` |
| 抖动网络 | 专服与客户端各增加 50 ± 10 ms 发包延迟。连招、调参、常规动作、抢采、锯木厂、开工、拾放和中途加入共 8 项通过。地形 CRC `2d8891fe` | 初测见 `animation-delay.txt`，修正后的复测见 `animation-sync.txt`、`animation-final-production.txt`、`animation-final-frames.txt` |
| 双视角截图 | 用 `$env:GH_POSE_FRAMES='1'` 后复跑 `WorkPose PoseMix`。两端各留 3 张拾放动作及 3 张连招画面 | `animation-final-frames.txt`、`P01-WorkPose-r1nxdziv/`、`P01-PoseMix-44plzna4/` |

### 9.2 手感与性能

Windows 11、Core Ultra 9 285K、RTX 3090。使用 Quinn Simple、ABP_Unarmed。以下为单次开发环境测量，绝对耗时受同机多进程和正在进行的编译影响。

**优化与校验。** 在 `P01-DebugInspect-3vrbfavb` 关闭监控的 3599 个样本中，战斗和施工分别有 2397 和 1790 次分配。`P01-PoseFallback-hv_owkfs/Client1.log` 的一次性调用栈定位到 UE 5.9 编辑器 `GetBonePose` 的压缩数据读锁。临时栈采集已移除。现由 UE 按片段关键帧采样，按序列、网格及 LOD 必需骨链共享局部变换。最后一名使用者离开时释放关键帧。穿戴时提前填表一度造成最大 20.70° 误差，改在角色骨骼求值后首次使用时建立。首次建立与 LOD 变更有一次性开销，不计入预热后的零分配结果。

`P01-PoseFallback-le1btpp2` 中，一端用 8 段片、每段 6 个时刻共检查 4272 个局部骨骼变换，直接与 UE 官方采样比较。最大位置误差 0.000018 cm，最大旋转误差 0.053889°，满足 0.05 cm 和 0.20° 测试门槛。共享关键帧数组合计 3024576 字节。另一端禁用全部可选序列，双端都通过替代姿态及钻孔握点检查。`animation-measure.txt` 还包含双端骑乘瞄准隔离测试。

**实际角色回调。** 在运行器上启用 `$env:GH_PROFILE_POSE='1'`，汇总两端实际角色回调，单位为微秒。短场景按流程结束，不把非配对样本当作基线。

| 场景 | 改造前样本数、P50 / P95 | 改造后样本数、P50 / P95 | P95 变化 |
| --- | --- | --- | --- |
| Actions | 3177，3.50 / 16.90 | 3012，5.60 / 16.64 | −0.00026 ms |
| ToolPose | 3161，3.60 / 23.99 | 3292，5.40 / 15.70 | −0.00829 ms |
| WorkPose | 基线观察端错过拾取 | 3325，4.70 / 16.80 | 无配对数据 |
| PoseMix | 新场景 | 2939，5.60 / 15.90 | 无配对数据 |
| ProductionPose | 新场景 | 3378，5.90 / 17.90 | 无配对数据 |
| DebugAnimation | 新场景 | 3000，6.00 / 19.40 | 无配对数据 |

两组可比较的 P95 增量均低于 0.20 ms 目标。对照目录为 `P01-Actions-4ybmuaxv` 与 `P01-Actions-0v1pjmq1`、`P01-ToolPose-zb5vyjq6` 与 `P01-ToolPose-59_n1szu`。优化前 `Actions` 的 P95 为 32.10 μs。新测量的 `ProductionPose`、`DebugAnimation` 使用 50 ± 10 ms 延迟，其余为普通网络。不同轮次受并发负载影响，小幅差异不代表稳定提速。

**连续采样。** 另设 `$env:GH_POSE_BUDGET='1'` 后运行 `python Tests/verify_journey.py DebugInspect --max-fps 60`。用 LOD 0 的真实网格副本，每帧分别运行选择器、三连击循环与镐铲交替施工，预热 10 秒后记录 60 秒。这里测的是指定层的计算成本。角色没有连续发送攻击或施工请求，实际战斗与采集结果由上表的联机场景验证。

| 监控状态 | 帧数 | 选择 P50 / P95（μs） | 战斗（μs） | 施工（μs） | 游戏线程（ms） |
| --- | --- | --- | --- | --- | --- |
| 关闭 | 3598 | 0.50 / 0.70 | 11.00 / 19.00 | 6.30 / 9.80 | 2.445 / 3.032 |
| 绘制 | 3598 | 0.50 / 0.70 | 12.00 / 21.90 | 7.00 / 11.70 | 2.713 / 3.551 |

原始记录见 `animation-final-probe.txt` 及 `P01-DebugInspect-ixd3k45d/Client1.log` 和 `Client2.log`。两端游戏线程计数器都先以一次真实分配校准。预热后选择、战斗和施工各层累计 `Malloc` 和 `Realloc` 均为 0。计数不包括调用方准备网格副本、测试记录数组、初始化和引擎其他线程。普通启动无调试 RPC。监控测试两端合计只有 `ServerHello` 2 次和 `ClientSnapshot` 2 次，运行器统计合计分别约 78.6 和 8264.2 字节。表现层沿用动作帧、一次性短事件和设施起点复制，没有增加逐帧动画 RPC。

### 9.3 A6 步射与骑射

**接入范围**　游戏实现、自动化和操作说明在 [GalaxyHaven](../GalaxyHaven/README.md)。GameTools 继续提供伤害结算。长弓复用已有背包和左右手挂点。下列命令在 GalaxyHaven 根目录执行，测试日志位于 `Saved/Logs/P01-场景名-随机串/`。

~~~powershell
python Scripts/prepare_weapons.py --check
python Tests/verify_journey.py Archery ArcheryInterrupt WeaponArt --max-fps 60
python Tests/verify_journey.py Archery ArcheryInterrupt WeaponArt --max-fps 60 --lag-ms 50 --variance-ms 10
python Tests/verify_journey.py DebugAnimation DebugServer DebugCatalog Mount ToolPose PackActions Server
~~~

- **输入与姿态**　按 U 持弓，右键过肩瞄准，左键按住拉弓、松开发射。X 收起。现有地表工具沿用 [GHHandSlots](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Inventory/GHHandSlots.h)。本机已核对 28 个武器与依赖文件。素材包中的待机、拉弓、搭箭、保持、松弦和收弓序列引用 MRPGT 的 `SK_Mannequin`。[GHToolPose](../GalaxyHaven/Source/GalaxyHavenClient/Private/Planet/GHToolPose.cpp) 在 Quinn 现有步态、蹲姿或座姿上解算上身、双手和弓弦。收起沿用原有换装，未导入第三方动画序列。
- **联网与结算**　[拉弓请求](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHBow.cpp)携带按压、生命和座位编号。按下与结束可靠发送，中途量化方向按最高 15 Hz 发送，松弦自带最终方向。专服复核状态、射向与箭袋并按本次按下时保存的规则结算。每发只扣一箭。[飞箭](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHArrow.cpp)走匀速直线，专服分段检测遮挡与兽体，客户端按发射快照显示，在权威终点停箭。训练兽只接受已连接对应营地的射手。默认携带 30 箭，步行持弓时 R 用 1 木材补最多 10 箭。
- **座位与调参**　按 J 连接营地，关闭面板后在营地旁按 H 上下车。[座位组件](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Mount/GHMountComponent.cpp)默认拒绝脱把，[独轮车配置](../GalaxyHaven/Config/DefaultGame.ini)明确允许长弓。车头和当地重力共同确定射界。F10 搜索 [`Bow.`](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHArcheryParams.inl)，其中 14 项由服务端控制，5 项只调整本机瞄准阻尼、握点、拉距与松弦回落。

**联机记录**　Win64 Development，UE 5.9 编辑器专服和两个独立 D3D11 图形客户端，客户端限帧 60，家园地形 CRC 为 `2d8891fe`。日志路径相对 GalaxyHaven 的 `Saved/Logs/`。Editor、Server、Client 构建均通过，见 `a6-final-Editor.txt`、`a6-final-Server.txt`、`a6-final-Client.txt`。独立专服与客户端目标只验证了编译。工具构建与安装通过，GameTools 67 项、GalaxyHaven 独立测试 4 项、编辑器动画自动化 3 项均通过，见 `a6-tools.txt` 与 `a6-animation-unit.log`。

| 用例 | 已验证结果 | 日志 |
| --- | --- | --- |
| [Archery](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/ArcheryNetworkTest.cpp) | 普通网络与各端 50 ± 10 ms 发包延迟。走动换装取消，蹲射和骑射各命中一次，训练兽生命 120 → 80 → 40。重复松手后仍只消耗 2 箭。下车补箭 28 → 30，木材 5 → 4。观察者的箭和木材不变。两种满蓄姿态下，搭箭点与副手握点误差在日志精度内均为 0.000 cm，根、骨盆和双腿未变 | `P01-Archery-rm8uklt8`、`P01-Archery-r921bgxg` |
| [ArcheryInterrupt](../GalaxyHaven/Source/GalaxyHavenServer/Private/Tests/GHArcheryTest.cpp) | 两端骑射中共同经历强制下车、重上车和受击死亡，迟到释放零发射、零扣箭。专服临时角色另测未配置座位、座位结束、后向及垂直越界、空箭袋、射速、挡墙与最大射程 | `P01-ArcheryInterrupt-envwhx1z`、`P01-ArcheryInterrupt-02s7hmpd` |
| WeaponArt | 实际 U 键与鼠标拉弓、退出环视取消、恢复瞄准、箭模型飞行、换剑和三连击。延迟下射手 29 箭，另一端 30 箭 | `P01-WeaponArt-ereqd165`、`P01-WeaponArt-12d6vs2x` |
| DebugAnimation、DebugServer、DebugCatalog | 伤害和箭速整批同步，两端握弓前移分别为 3.5 和 −2.5 cm。只读拒写、非法值与混合应用时机拒绝、骑射角度复位通过。调试桥逐项验证 230 / 230 | `P01-DebugAnimation-l6ojxz55`、`P01-DebugServer-gunnv996`、`animation-a6-catalog-multi.txt` |
| 既有功能 | Server 的 6 项专服测试、Mount、ToolPose、PackActions 与 WildCombat 双端通过。目录检查初次因平台探测锁超时，沿用现有 `GH_TEST_MULTIPROCESS=1` 后单独复测通过 | `animation-a6-regression.txt`、`animation-a6-weapons.txt`、`DebugBridge-307h4ht0` |

最终汇总为 `animation-a6-final.txt` 和 `animation-a6-final-lag.txt`。三组用例在两种网络条件下均通过，包括松弦回落与冷却同时开始的断言。前一组开启 `GH_POSE_FRAMES=1`，后一组关闭截图并采样。

**冷却边界**　专服最多提前一个方向采样周期接收按压，蓄力起点取服务端冷却结束与收包时刻中较晚者，发射仍检查完整间隔。在 `P01-Archery-nrf7c99m/Server.log` 中，第 6 次按压在 27.055 s 到达，蓄力从 27.056 s 开始，与前次发射 26.456 s 相隔 600 ms。自动化通过 `LogGHArchery Verbose` 记录请求与收发时刻。

**渲染卡顿**　开启截图时，输入事件发生在耗时的截图操作之后，原先用帧首时间记录松手，导致下一次按压早到 366 ms，专服拒绝。见 `P01-Archery-ez7kuy35/Server.log`。改用本机单调时钟计算按压、松弦回落和冷却，专服仍按模拟时钟裁决。保留截图复测后，`animation-a6-clock.txt` 三组均通过。命中测试直接输入指向训练兽的世界方向，实拍中的相机准星不用于该断言。鼠标和相机射线由 WeaponArt 独立覆盖。

设置 `GH_PROFILE_POSE=1`、关闭截图，汇总 `P01-Archery-r921bgxg` 双端日志中的 `GHPose cost_us`。驾驶端 1851 次，P50 / P95 为 9.9 / 57.6 μs。观察端 1901 次，P50 / P95 为 10.9 / 55.2 μs。该短场景采样包含两名角色和换装、翻滚等阶段，未测 A6 专属增量、持续多射手并发或网络带宽。

### 9.4 A6.5 弓箭实战修复

**验收路径**　在 [GalaxyHaven](../GalaxyHaven/README.md) 根目录执行。一个编辑器专服、两个独立的 D3D11 图形客户端，限帧 60。第二轮在专服和每个客户端分别启用 50 ± 10 ms 发包延迟。需要对照画面时在启动前设置 `$env:GH_POSE_FRAMES='1'`。

~~~powershell
python Tests/verify_journey.py ArcheryInput WildArchery ArcheryParty ArcheryQuiver Archery ArcheryInterrupt WeaponArt --max-fps 60
python Tests/verify_journey.py ArcheryInput WildArchery ArcheryParty ArcheryQuiver Archery ArcheryInterrupt WeaponArt --max-fps 60 --lag-ms 50 --variance-ms 10
python Tests/verify_journey.py TrainingServer WildServer WildCombat FightAndLoot Mount ToolPose PackActions DebugAnimation DebugServer DebugCatalog
~~~

[新输入用例](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/ArcheryInput.cpp) 从 Slate 注入按键、鼠标按下、移动和松开，按实际镜头修正准星。视图必须获得键盘焦点并捕获鼠标。攻击方向由地表视图计算。营地委托、测试靶位置、最后一箭库存和座位失效由测试布置。保留直接调用规则的边界测试，分开记录输入、权威裁决与观察端断言。自动化离屏运行并关闭声音，手动评价跟手感和试听仍需在游戏里进行。

| 实战场景 | 检查内容 | 隔离环境的普通网络与延迟结果 |
| --- | --- | --- |
| ArcheryInput | H 上车、U 持弓、右键过肩、左键拉弓，W 前进后加 D 转向，松手射击，停车下车后按 R 制箭、K 换剑 | 两轮都只射一箭，训练兽 120 → 80。延迟轮松手速度 730.2 cm/s，驾驶端转向 38.4°，观察端 38.6° |
| WildArchery | 在普通脱战距离外射中移动野怪，复核追击、第二次蓄力和射手归属 | 首箭分别在 21.71 米、21.76 米处发射。两端均见野怪追击，生命 80 → 40 → 0，射手剩 28 箭，观察者 30 箭 |
| ArcheryParty | 两名射手接同一委托，交替命中三次，经历预警和反击后分别领取个人战利品 | 初次射距约 20.3 米和 22.9 米。两人生命剩 80 和 90，每人均可领取一次，弹药各扣 2 支和 1 支 |
| ArcheryQuiver | 拉弓时拒绝制箭，F 拾取后松手，最后一箭后等冷却结束，再补箭、上车拉弓并使座位失效 | 仅一次发射。观察者看到空弦与重新搭箭。射手 1 → 0 → 10 箭，背包只提交拾取和制箭，失座后迟到的松手不再扣箭 |

**规则边界**　野怪受箭伤后短暂失去视线时向最后已知位置移动，领地和持续遮挡仍限制追击。首轮山脊场景出现追击失败，后续移动靶会预检可走地面，未覆盖任意山脊的绕路寻径。训练兽独立保留同一生命的近战在场资格与限时箭伤贡献，反击需重新检查视线，补刀者也要满足奖励条件。座位失效使用当前机械独轮车的座位版本和可用状态。箭袋数量由拥有者接收，旁观者只需知道是否有箭和冷却结束时间。

**调参**　[弓箭表](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHArcheryParams.inl) 新增 12 项，覆盖采样与复核、步射后向容差、停箭、制箭木材、举弓、回弹、开肩、转体、伸展、准星反馈和音量。[野怪表](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHWildArcheryParams.inl) 新增 3 项，[训练兽表](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHTrainingArcheryParams.inl) 新增 4 项。现有 `Training.SpawnDistanceCm` 仍默认 450 cm，可调至 4500 cm。在地表召唤后生效，落点受地形和遮挡限制。

**实际工作区复测**　GalaxyHaven 基于 `4343757`，保留工作区当前的热栏、地表界面和建造改动。使用平级 GameTools `aa47647` 的开发模式，68 项工具测试和 4 项游戏独立测试通过。核对了 28 个武器和依赖文件。远端 GameTools main 仍在 `f1b69f8`，无法通过该锁定版本复现本轮开发依赖，保留原有 `dependencies.yaml`。运行环境为编辑器专服与图形客户端，独立 Server、Client 目标验证编译。

在 `Saved/Logs/P01-ArcheryInput-62fw3dbj` 中，延迟轮驾驶端松弦前移动 149.6 cm，转向 38.3°，速度 730.0 cm/s。观察端采样到转向 38.6°、拉弓移动峰值 695.7 cm/s。两端按照各自的帧与复制时刻读取，不能用两个峰值推算同一时刻的位置误差。专服只生成一箭，伤害 40，剩 29 箭。两端训练兽生命都为 80。

**失败复盘**　隔离轮 `P01-WeaponArt-r6uj0gaf` 中，关闭野怪主动索敌仍允许随机野怪走进长剑范围，切剑后首击命中野怪并引发反击。固定靶场自动化通过 `-GHArcheryRange` 隔离随机刷怪。野怪追击仍由 WildArchery 与 WildCombat 专门覆盖。混合场景的近战选敌规则未改动。

**最终结果与证据**　以下文件均相对 GalaxyHaven 的 `Saved/Logs/`。调试工具默认关闭。调试场景按独立测试进程授权。

| 项目 | 结果 | 日志或画面 |
| --- | --- | --- |
| 弓箭全组 | 7 个场景在普通网络和延迟网络各通过一轮。14 轮共 42 份三端日志的地表与网格校验值均为 `2d8891fe`，未见错误、网络或角色告警。延迟组全部确认 50 ms 及 10 ms 浮动生效 | `a65-full.txt`、`a65-full-lag.txt` |
| 双人射位复核 | 最后一次测试调整仅改变射手站位。先转向目标，再用 D 横移约 1.91 米避开摊位。两个客户端分别在约 20.3 米与 22.8 米处完成射击、受击和领奖，普通与延迟复测都通过 | `a65-latest-party.txt`、`a65-latest-party-lag.txt`，画面见 `P01-ArcheryParty-9z47_9hi/Client2-PartyDraw.png` |
| 低帧率骑射 | `ArcheryInput --max-fps 30 --lag-ms 50 --variance-ms 10` 通过。驾驶端松弦速度 731.0 cm/s、转向 38.2°，观察端记录 731.2 cm/s 和 38.6°。专服扣一支箭，目标 120 → 80 | `a65-fps30.txt`、`P01-ArcheryInput-7fba5l94` |
| 既有功能 | TrainingServer、WildServer、DebugServer、DebugAnimation、双端 Hotbar 与单客户端 PlacementInput 均通过。隔离环境另通过 WildCombat、FightAndLoot、Mount、ToolPose、PackActions | `a65-smoke.txt`，另见 GameTools 的 `build/A65/GalaxyHaven/Saved/Logs/a65-regression.txt` |
| 调参 | 252 / 252 项通过越界拒绝、单步修改、观察端同步或本机隔离及复位。动作回归中基础伤害和箭速按同批修改从 20、3500 变为 28、4200 | `a65-bridge.txt`、`DebugBridge-udy9y1fk`、`P01-DebugAnimation-hc1mgquy` |
| 构建 | Editor、Server、Client 通过。工程布局 12 项、调试隔离 7 项和动作清单 3 项通过 | `a65-latest-editor.txt`、`a65-verify-server.txt`、`a65-verify-client.txt`、`a65-active-tools.txt` |
