# 角色战斗 · 分阶段开发任务书

> 临时设计稿 · 2026-12-19 · **GameTools P0–P2 和 GalaxyHaven FG0–FG3 已实施**。接续 [B1R 单次命中](PLAN-p0-p1.md) 和 [Action](modules/action/README.md)。接口见 [Combat](modules/combat/README.md)，调参命令见[示例](examples/README.md#战斗调参和回放)。第 8 节记录验证范围。

**首个交付场景**　同一只 120 生命的训练兽，旧普攻与重击的扣血、倒地结果保持不变。给测试目标增加护盾后，一次混合攻击先破盾再扣血，治疗不能复活。随后在双目标练习中验证格挡、破防、削韧和闪避。同一挥击扫过多个碰撞体只结算一次，下一段可以再次命中。倒地、重发和刷新都不能重复发奖。

**实施选择**　继续扩展 `GameTools::Combat`。保留六参 `resolve_hit` 及原测试。新增四个小接口，分别计算一击、治疗、有效攻击时段和防御反应。角色、攻击实例、命中记录和状态提交都归调用方。游戏接入见[开发服战斗练习](../GalaxyHaven/README.md#开发服战斗练习)。

**调用顺序**　技能与动作准入 → 启动招式 → 按需取攻击有效段 → 游戏确认接触并去重 → 读取属性快照 → 普通命中用 F1，有防御反应用 F4（内部调用 F1）→ 权威提交 → 通知受击或倒地。治疗单独走 F2。

[派工](#dispatch) · [依据](#basis) · [共同约定](#rules) · [接口与单测](#cards) · [组合验收](#scenarios) · [游戏接入](#game) · [构建验证](#verify) · [交接记录](#log)

<a id="dispatch"></a>
## 1. 交给 Codex 的指令

**历史派工指令**　P0–P2 已交付，复测从第 7 节开始。以下保留原始任务范围，后续按第 8 节的状态续做。

> 在 GameTools 执行 PLAN-combat.md 的 F0、F1、F2、F3、FT1 和本批 FV。先读 AGENTS.md、根 README、modules/combat/README.md 和本稿。主 Agent 复核基线、冻结接口，随后使用三位子 Agent 并行完成 F1、F2、F3，各自只写指定的头、实现和单测。主 Agent 负责共享文件、组合示例、独立对照、计时及安装验收。一次只运行一套正式构建。按第 8 节回填实际结果、未测项和下一步。保留当前工作区已有改动，不改 docs/、其他仓库和依赖锁，不自动提交或推送。

**后续批次**

> 执行 PLAN-combat.md 的 F4、FT2 和本批 FV。核实前置后，可并行做 F4、防御独立对照和 FT2 的输入回放夹具。F4 的接口与单测通过后再合并结算逻辑。完成四模块、缺组件及全量验收，回填第 8 节。范围仍限 GameTools。

> 执行 PLAN-combat.md 的 FT3，复用现有接口验证周期效果和触发限制，只交付示例、注册、说明与验收。暂不增加公共效果框架。

| 批次 | 前置与独立工作 | 主 Agent 合流点 | 结束条件 |
|---|---|---|---|
| F0 准备 | 读当前源码、Git 状态和第 8 节，重跑旧用例。确认没有同名新增接口 | 冻结第 3、4 节字段、顺序、测试向量和文件归属 | 记录旧结果与已有失败，能区分本次引入的回归 |
| P0 数值和有效段 | F0 后甲做 F1，乙做 F2，丙做 F3。三者不相互引用 | FT1 依赖 F1、F2、F3。FV 先写独立预期，接口到位后接入 | Combat 单模块可用，旧接口与新路径对照一致，外部示例通过 |
| P1 实战组合 | F4 仅依赖 F1。F4 接口确定后可分人做对照和输入回放 | FT2 依赖 F1、F3、F4 及已有 Action、Skill、Attributes。主 Agent 维护集成文件 | 同一组接触数据换步长、重放和重排碰撞体仍得同一结果 |
| P2 效果示例 | FT3 仅依赖 F1、F2，可与 P1 并行 | 示例独立注册，复查提交次数 | 周期伤害、刷新、治疗、反伤终止有可执行断言 |
| FG 游戏批次 | 另行指定在 GalaxyHaven 执行。FG0 可在 P0 后开始 | 按第 6 节先比对再切换 | 专用服与双端通过，库验证和游戏验证分开登记 |

**写入范围**　F1–F4 各自独占 `modules/combat/include/gametools/combat/<主名>.hpp`、`modules/combat/src/<主名>.cpp`、`modules/combat/tests/<主名>_test.cpp`。主名见第 4 节。FT 卡各占一个 `examples/*.cpp`，FV 占第 7 节两个验证源文件。并行写回放夹具时，将整个 FT2 文件交给同一人，按接口先写输入，后补断言。单人开发沿依赖顺序逐卡完成。

**共享文件只有一个写入者**　主 Agent 负责所有 CMake、README、本稿和原接口审查。子 Agent 交付变更清单、边界用例、已测与未测项。源码到位后由主 Agent 分批注册，禁止多进程写同一构建目录或安装前缀。无需拆新模块、引第三方库或改 `cmake/Modules.cmake`。

<a id="basis"></a>
## 2. 现状与设计依据

### 2.1 本仓库与实际调用方

| 已核对的入口 | 需要保留的行为与本次增量 |
|---|---|
| [Combat 接口](modules/combat/include/gametools/combat/damage.hpp)、[实现](modules/combat/src/damage.cpp)、[单测](modules/combat/tests/damage_test.cpp) | B1R 已区分理论伤害、实际扣血和本次倒地。保留签名、符号、枚举、字段顺序、逐步取整及异常返回。新接口复用其单分量计算 |
| [装备](modules/equipment/README.md)、[属性](modules/attributes/README.md)、[穿脱示例](examples/equipped_hit.cpp) | 装备只规划槽位，属性从基础值重算。示例用修正项模拟穿脱，实际链接 Attributes 与 Combat。战斗只读最终数值，不能再加一遍装备或 GAS 加成 |
| [动作](modules/action/include/gametools/action/action.hpp)、[技能](modules/skill/include/gametools/skill/eligibility.hpp) | 动作已有准入、取消窗、推进、缓存和快照。技能已有学习与释放资格检查。补有效攻击时段和受击结果，复用现有时钟。技能消耗和冷却由调用方提交 |
| [结构破坏](modules/destruction/README.md)、[体素](modules/voxel/README.md) | 工作区另有建筑耐久和稀疏伤痕。角色生命、建筑接头、体素格分开处理，同一爆炸由游戏分发到相应规则 |
| [GalaxyHaven 动作](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp)、[训练兽](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingBeast.cpp) | 已有三段普攻 20/25/35，蓄力重击 30–60。当前普通攻击在服务端通过准入、距离和遮挡后立即结算。训练兽直接持有生命，反击读取玩家防御并写 GAS 生命。新增有效段先用于示例和新招式 |
| [旅程请求](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp)、[服务端业务](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp)、[疾步](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Abilities/GHAbilities.cpp) | 已有最近 32 笔请求回执、遭遇代次与蓄力编号复核。疾步由 GAS 提交体力和冷却。一次请求产生多个伤害段时，还需单独处理每段的接触记录 |

没有平级游戏仓库时，F0–FT3 可直接用下文数据执行。所有游戏文件链接只用于核对现有接入点。

### 2.2 成熟项目中采用的做法

| 一手资料 | 参考点 | 在本项目中的具体选择 |
|---|---|---|
| [Epic Lyra · Health、Combat 与执行计算](https://dev.epicgames.com/documentation/unreal-engine/abilities-in-lyra-in-unreal-engine?lang=en-US) | 伤害、治疗、生命归零通知各有明确处理位置 | F1/F2 产出差量和终值。只有权威方写生命，归零后再通知 AI、任务和表现 |
| [Cataclysm: DDA · damage.cpp](https://github.com/CleverRaven/Cataclysm-DDA/blob/master/src/damage.cpp) | 一次攻击可含多个伤害单元，每项携带伤害与穿透信息 | F1 逐项扣防和抗性，再合计结算一次护盾。元素表、属性映射和配装数据留给游戏 |
| [Veloren · 近战检测](https://docs.veloren.net/src/veloren_common_systems/melee.rs.html) 与 [格挡、招架和韧性](https://docs.veloren.net/src/veloren_common/combat.rs.html) | 空间检测、攻击能否被防住、目标朝向和韧性变化有各自的判定 | F3 给检测时段，游戏提供真实接触和朝向，F4 返回防御结果与反应。沿用本库整数算法 |
| [Epic GAS · 持续时间、周期与叠层](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-effects-for-the-gameplay-ability-system-in-unreal-engine) | 引擎已有运行中效果、周期执行和叠层策略 | FT3 只验证到期事件如何复用伤害与治疗。GAS 负责效果实例、定时和清除 |

上述项目提供职责划分的参考。以下倍率、窗口、破防策略和测试数据由本稿定义，未移植外部源码或资源。

<a id="rules"></a>
## 3. 共同约定

- 对外命名空间 `gametools::combat`。下文 `i32/i64/u32` 表示对应的 `std::int32_t/std::int64_t/std::uint32_t`，`span` 表示 `std::span`。接口表按聚合字段顺序列出，函数均为 `[[nodiscard]]`、`noexcept`。返回值不持有输入视图。示例用局部数组保证视图有效。
- 数值用非负整数，比例用基点，10000 表示 100%。除法向下取整。时间为同一动作实例内的相对整数毫秒。确认命中、是否暴击、阵营、方向、距离、随机数和属性快照由调用方提供。禁止访问系统时间、随机源、引擎对象或全局可变状态。F1–F4 热路径无堆分配。
- 数值接口复用 `damage.hpp` 的 `HitStatus::{Success, InvalidInput}`。先校验所有字段，含未生效的倍率、格挡参数和最后一个分量。拒绝时所有差量、理论伤害与事件标记归零，所有返回的状态值保留原输入，负值也原样返回。成功且无变化与拒绝分开。不得以伤害为零推断失败。
- **一次命中**可以同时含多个分量，整击只做一次格挡、吸盾、削韧和倒地判定。**多段攻击**按接触顺序逐次读取上一次结算后的快照，不能合并后只扣一次防御。**多个目标**各有独立状态。首版不提供全场管理器、目标搜索或通用事件总线。
- **提交顺序**　先检查请求与最新状态，再在副本上计算，最后复核实例、代次和版本，提交一次。写终值与施加差量二选一。提交成功后才发布破盾、受击、倒地等事件。提交失败不得占用命中记录或推送效果。已成功启动的动作成本与后续命中分开，挥空、被闪避和后续目标失效不重新收费，也不自动退款。

<a id="cards"></a>
## 4. 开发卡与单测

### F1 · 一次混合命中、穿透与护盾

**文件主名** `strike`，前置 F0。按下列字段实现，新增函数不改变旧函数的实现路径。

```text
DamagePart   { i32 attack, defense, penetration, resistance_bp }
Strike       { span<const DamagePart> parts, bool critical, i32 critical_bp }
Vitals       { i32 hp, shield }
StrikeResult { HitStatus status, i64 damage, i32 absorbed, applied,
               Vitals after, bool shield_broken_now, downed_now }

resolve_strike(Strike strike, Vitals before, i32 block_bp = 0) -> StrikeResult
```

1. 每击 1–16 个分量，先检查长度。攻击、防御、固定穿透、生命、护盾非负。暴击倍率 10000–100000，抗性和整击格挡减免各为 0–10000。空列表、超限或任一非法值整击拒绝。
2. 调用方将物理、元素等映射成分量，按同一防御口径预先归并攻击来源。用 i64 累加非负值，每次加完若超过 INT32_MAX 就拒绝，不能截断或拆项绕过。同一分量内只扣一次防御。无视防御与抗性的分量传零防零抗，仍参与本击的暴击、格挡和吸盾。重复传两个分量按两项分别扣防，库不猜测类型或自动归并。
3. 每项有效防御为 `max(0, defense - penetration)`。先校验原始值，防止负防御被截成合法值。复用 `resolve_hit(attack, 有效防御, critical, critical_bp, resistance_bp, before.hp)`，检查状态并只累加 `damage`。每项先扣防至最低零，再乘暴击倍率取整，再乘剩余比例取整。严禁累加已按生命截断的 `applied`。
4. `damage = sum × (10000 - block_bp) / 10000`，只对总和取整一次。全程用 i64，最大总和为 `16 × 10 × INT32_MAX = 343597383520`，再乘 10000 安全。不得用 i32 计算生命加护盾。
5. 若原生命为零，仍返回理论伤害，生命和盾都不变。否则 `absorbed = min(shield, damage)`，`applied = min(hp, damage - absorbed)`。从原值分别减去两项得到 `after`。仅对应资源从正值降到零时置位，破盾与倒地可同时发生。复杂度 O(分量数)。

表中未列的防御、穿透、抗性、护盾和格挡均为 0，默认生命 100。默认无暴击，仍传合法倍率 10000。溢出伤害按 `damage - absorbed - applied` 推导，无需新增字段。

| 输入 | 必须断言 |
|---|---|
| 单项攻击 100、防御 20、无穿透、暴击 15000、抗性 2500，血 60 盾 0 | 理论 90、扣血 60、倒地。无穿透、无盾、无格挡时与旧接口逐字段对照 |
| 攻击 3，暴击 15000，抗性 3000 | 先得 4 再得 2。把两个比例合并会错算为 3 |
| 两项 `(100,20,5,2500)`、`(10,0,0,0)`，暴击 15000，血 60 盾 30 | 第一项 85→127→95，第二项 15。理论 110、吸收 30、扣血 60、溢出 20、双标记真。交换顺序结果相同 |
| 两项各 1 点，无暴击，格挡 5000 | 总和 2 取半得 1。若分项格挡会错得 0 |
| 攻击 8、防御 3、穿透 9，盾 8、血 1 | 穿透不增加攻击，恰好破盾，血仍为 1 |
| 16 项均为最大攻击，十倍暴击，血盾均为 INT32_MAX | 理论值为上述上界，吸盾和扣血均为 INT32_MAX。再测 17 项、末项负穿透、负盾、未暴击但倍率非法，均不得部分生效 |

补测全抗、格挡 10000、零生命仍有盾、初始零盾、恰好倒地。任意合法结果满足 `i64(absorbed) + applied <= damage`，预览两次逐字段一致。

### F2 · 治疗

**文件主名** `heal`，前置 F0。只依赖现有 `damage.hpp` 中的状态定义。常量时间。

```text
HealResult { HitStatus status, i32 restored, hp_after }
resolve_heal(i32 hp, i32 max_hp, i32 amount) -> HealResult
```

要求 `max_hp > 0`、`0 <= hp <= max_hp`、`amount >= 0`。活着时先算 `restored = min(amount, max_hp - hp)`，再加回生命。已倒地、满血或零治疗均成功但恢复零。护盾补充、复活与重生单独由调用方处理。

**验收**　血 95/100 治疗 20 只回 5。血 0/100 治疗 20 仍为 0。血 1、上限与治疗量均为 INT32_MAX 时恢复 INT32_MAX−1。另测满血、零治疗、上限零、负数和原生命超过上限，拒绝时不能偷偷限幅。

### F3 · 按动作时间裁剪有效攻击段

**文件主名** `hit_window`，前置 F0。与 Action 的取消窗口分别维护。这里计算本步需要检测的时间区间，真实接触由游戏提供。

```text
HitWindow    { i64 begin_ms, end_ms }
HitSlice     { u32 segment, i64 begin_ms, end_ms }
WindowStatus { Success, InvalidInput, BufferTooSmall }
WindowResult { WindowStatus status, std::size_t count }

collect_hit_slices(span<const HitWindow> windows, i64 duration_ms,
                   i64 from_ms, i64 to_ms, span<HitSlice> out) -> WindowResult
```

- 单条攻击轨道允许空表，项数不超过 UINT32_MAX。按开始时间升序，窗口可相接、不能重叠。每项须满足 `0 <= begin_ms < end_ms <= duration_ms`。要求 `duration_ms > 0` 且 `0 <= from_ms <= to_ms <= duration_ms`。输入输出存储不重叠，由调用方保证。
- 本步覆盖 `[from_ms, to_ms)`。逐窗取 `lo = max(from_ms, begin_ms)`、`hi = min(to_ms, end_ms)`，仅在 `lo < hi` 时按原顺序输出 `{原数组下标, lo, hi}`。段号从 0 开始，同一段跨步仍使用同一编号。禁止按输出位置重编号。仅比较端点，无需做可能溢出的时间加法。
- 第一遍校验整表并计数。非法优先，返回 0 项。空间不足返回所需项数。两种失败均不写输出。第二遍只写成功前缀，尾部保持不变。空步也完整校验。O(窗口数) 时间，O(1) 额外空间。

**验收**　动作时长 300，窗口 `[100,160)`、`[240,280)`。90→100 为空，100→101 输出段 0 的首毫秒，160→240 为空，250→300 只输出段 1 的 `[250,280)`。90→300 依次输出两整段。容量 1 返回需要 2 且整块哨兵不变。再测末项非法且容量不足、相邻窗、暂停、倒退、越界和 INT64_MAX 终点。

### F4 · 格挡、招架、破防与削韧

**文件主名** `contact`，只依赖 F1 的 `strike.hpp`。游戏把接触瞬间的状态映射为普通参数。这个入口负责一次完整接触，调用方选择 F4 时不要再单独调用 F1 扣血。

```text
Defense        { bool evading, in_arc, parrying, blocking, i32 stamina, poise }
Impact         { bool parryable, blockable, i32 block_cost, block_bp, poise_damage }
DefenseOutcome { Inactive, Evaded, Parried, Blocked, GuardBroken, Hit }
Reaction       { None, Stagger, Down }
ContactResult  { StrikeResult hit, DefenseOutcome outcome, Reaction reaction,
                 i32 stamina_after, poise_after, bool poise_broken_now }

resolve_contact(Strike strike, Vitals before, Defense defense, Impact impact) -> ContactResult
```

`DefenseOutcome`、`Reaction` 为有作用域枚举。唯一成功标志是 `hit.status`。体力、韧性、格挡成本和削韧量非负，`block_bp` 在 0–10000。即使闪避或目标已倒地也要验证所有字段。失败按第 3 节返回，防御结果为 Inactive、反应为 None。成功按下表从上往下取首个匹配项。

| 条件 | outcome | 传给 F1 的减免 | 体力扣除 | 韧性扣除 |
|---|---|---:|---:|---:|
| 原生命为零 | Inactive | 0，保留 F1 理论伤害 | 0 | 0 |
| `evading`，游戏已确认此击可被避开且闪避生效 | Evaded | 10000 | 0 | 0 |
| 正面防御范围内，招架中且攻击可招架 | Parried | 10000 | 0 | 0 |
| 正面防御范围内，格挡中、攻击可格挡、体力 ≥ 成本 | Blocked | block_bp | block_cost | 0 |
| 同上但体力不足 | GuardBroken | 0 | 剩余全部 | min(韧性, 削韧量) |
| 其余，包括背击和不可防御的攻击 | Hit | 0 | 0 | min(韧性, 削韧量) |

- `in_arc` 表示在正面防御范围内。招架和格挡同时开启时，不能招架的攻击仍可尝试格挡。零成本格挡有效。防御判定后只调用一次 F1，若 F1 拒绝则丢弃拟扣成本。时间复杂度同 F1。
- 韧性按独立冲击量扣减。Hit、GuardBroken 即使被护盾完全吸收仍可削韧，纯免疫或不造成冲击的攻击由游戏传零削韧。只在韧性从正数降至零时设置 `poise_broken_now`。不自动回韧。破防与韧性归零分开记录。
- 只发一个主反应。新倒地为 Down，否则破防或本次韧性归零为 Stagger，其余为 None。两种归零可同时为真。Parried 只报告招架成功，对攻击者的僵直由游戏另行处理。霸体、僵直时长、硬直动画和恢复时机留在调用方。

**验收**　沿用 F1 的 110 点混合攻击。每行从 `Vitals{60,30}`、`Defense{false,true,false,true,10,6}` 和 `Impact{true,true,10,5000,6}` 重新开始，只改该行列出的字段。无防御动作时将 `blocking` 设为 false。

| 变体 | 结果 |
|---|---|
| 正面格挡，体力 10 | Blocked，伤害 55，吸盾 30、扣血 25，剩血 35、体力 0、韧性 6，反应 None |
| 正面格挡，体力 9 | GuardBroken，体力和韧性清零、盾破、倒地。保留韧性归零标记，只报 Down |
| 背击，体力 10，生命改为 100 | Hit，体力仍 10，剩血 20，韧性 0，Stagger。下一次把伤害调为 1，原韧性 0 不重复失衡 |
| 正面同时可招架和格挡 | Parried，生命、盾、体力、韧性不变。禁用招架则落到 Blocked。再加闪避优先 Evaded |
| 盾改为 120，无防御动作 | 吸收 110，剩盾 10，未扣生命，韧性归零，Stagger |
| 闪避中且末分量非法，或未举盾但成本为负 | InvalidInput，原四项状态逐字段不变，无任何反应 |

<a id="scenarios"></a>
## 5. 组合验收

### FT1 · 新旧训练场对照

**文件** `examples/combat_training.cpp`，只链接 Combat。输入写成固定测试数据，每一步都断言，不依赖引擎或真实时钟。

1. 旧路径与 F1 分别从 120 血、零盾出发，依次打 20、25、35、60。两条路径均为 `120 → 100 → 75 → 40 → 0`。最后一击只扣 40，只有这次倒地。零血追加一击和治疗均不能产生第二次事件。反击 12，防御 0/2 时应扣 12/10。
2. 独立样例从血 60 盾 30 开始。F3 一次跨过两个窗口，各提供一次接触，第一段 20，第二段 35，均无减免。结果为血 60 盾 10 → 血 35 盾 0。F2 治疗 40，上限 60，只恢复 25。
3. 在另一份副本上复核 F1 的 110 点混合攻击。末分量改为非法后，拒绝整击，原盾和原血不变。预览后执行只能提交一次差量。

### FT2 · 双目标交战、打断和回放

**文件** `examples/combat_sequence.cpp`，只链接 Attributes、Combat、Skill、Action。用固定的带时间戳接触列表模拟引擎检测。示例内维护局部角色状态、已处理请求与命中记录，禁止把这些容器放进公共头。

**启动**　以一招测试用的双段技能为例。调用 `skill::check_cast(true,false,25,25,0)`、`action::decide`，从 `attributes::evaluate` 取基础 18 加固定 2 得到攻击 20。检查所有状态，在动作槽副本上 `start`，成功才提交动作、体力 25→0、冷却 2000 ms 和新的攻击实例。模拟未学、剩余冷却 1 ms、体力 24、动作冲突、属性非法及提交前版本变化，均不得启动或收费。该费用只用于示例，原游戏普攻不新增消耗。

**推进**　全身组 0，攻击优先级 10，时长 300 ms，用 F3 的两个窗口。保存旧进度，`advance` 后按实际新进度裁剪。完成帧仍有最后一段待结算，处理完再 `finish`。从事件发生时刻的快照取防御状态。若步内发生取消或替换，先结算到切换时刻的左侧，切换及之后的旧攻击作废。没有历史姿态的游戏应使用子步检测，不能用帧末姿态推断整段。

**一次接触如何提交**

1. 服务端先核对攻击实例仍有效、目标身份和生命代次一致、阵营和空间检测通过。用仿真时间戳排序，按各自起始时刻扣除暂停区间换算动作进度，要求接触在当前切片 `[lo, hi)` 内。暂停时不采集。按仿真接触时刻、攻击者身份、权威攻击序号、段号、目标身份、稳定碰撞体编号升序处理。对相同目标按最新状态逐击处理。
2. 命中键为 `(攻击者实例及生命代次, 权威攻击实例, 段号, 目标实例及生命代次)`。同键只取首次有效接触。碰撞体编号不入键。被遮挡、过期、已倒地、非法输入或提交失败均不消耗该键。闪避、招架、格挡、纯吸盾和合法零伤害都消耗本段机会，防止同段末尾再次穿过防御。
3. 每个有效键是一个提交单元。预演 F4，写入前复查双方版本和攻击实例，成功时一并更新数值与命中记录，之后再通知反应。若失败，丢弃本次暂存，已提交的其他接触不回滚。新倒地只发一次事件。示例用计数器代替实际任务与掉落。
4. 攻击结束或取消时释放该攻击的命中集合。迟到数据先经有效实例校验，不能因集合清空再次生效。网络重发由请求回执挡住。动作组内 `serial` 在快照恢复后可能重现，不能单独充当权威攻击编号。预测回退只重放表现，已提交的扣费、伤害和奖励不得跟着动作快照重放。

**可复现输入**　目标甲为血 40、盾 5、体力 10、韧性 6，始终正面格挡。目标乙为血 50、无盾、无格挡，只在 `[100,130)` 闪避。两人防御与抗性均为零，无暴击。此招可格挡，成本 10，减免 5000，削韧 6。乙初始韧性 0。

| 接触时间 | 注入的接触 | 提交后应观察到 |
|---|---|---|
| 100 ms | 甲两个碰撞体、乙一次 | 甲只挡一次，吸盾 5、扣血 5，血 35、体力 0、韧性 6。乙闪避，血 50 |
| 150 ms | 再次扫到甲乙 | 两人已消耗本段机会。乙闪避虽已结束仍不扣血 |
| 160 ms | 第一个窗口右端点 | 不产生检测结果 |
| 250 ms | 第二段扫到甲乙 | 甲破防，血 15、韧性 0，只触发一次 Stagger。乙血 30。总共提交 4 个命中键 |
| 新攻击 | 对甲独立打 20 点，再发同号请求 | 只扣 15，只产生一次倒地、一次击败通知。旧接触不能伤害刷新后的甲 |

**额外分支**　同一输入分别一次推进 300 ms、按 10 ms 推进和不等步长推进，打乱同帧碰撞体顺序，比较完整事件序列和最终数值。另开分支测试以下情况。

- 允许同组闪避在 `[180,300)` 打断。闪避优先级 20、类别位 1 与取消窗掩码相同，零消耗、独立冷却就绪。179 ms 调用 `decide` 时显式传 `BufferMode::OnConflict`，得到 Buffered 后 `offer`，到期设为 399 ms。180 ms 先 `peek` 并重查资格与目标，再在副本上 `start` 和 `take`。成功后 250 ms 的旧段失效。另测 399 ms 缓存已过期、目标换代和同优先级无法打断。
- 普通打断遵守 Action 规则。强制失衡由示例显式 `cancel` 目标正在执行的动作，保留缓存并在恢复后重查。倒地调用 `reset` 清缓存。仅对预测槽副本模拟 `capture/restore`，权威攻击实例、回执和命中集合不回退。重放同一请求核对命中与收费计数。
- 同键第一次提交前人为令版本失效，确认没有消耗键，刷新快照后仅成功一次。两名攻击者同刻打剩余 1 血目标，顺序固定，第二击看到已倒地，不重复通知。

### FT3 · 可选的持续效果示例

**文件** `examples/combat_effects.cpp`，只链接 Combat。模拟调用方提供的到期事件列表，不在 Combat 内维护计时器。首版仅验证下列策略，避免同时在 GAS 和库内推进相同效果。

- 同一来源对同一目标的灼烧最多两层。0 ms 施加，持续 3000 ms，1000 ms 后首跳，每层每跳 3 点。1500 ms 再施加时增加一层并刷新结束时刻至 4500 ms，保留下次跳点。有效期左闭右开。1000、2000、3000、4000 ms 依次扣 3、6、6、6，初始 30 血剩 9。另测未刷新时 3000 ms 不跳、上限不加层、驱散后不跳、换代后旧事件失效。
- 到期事件按时间处理，同刻先处理到期和驱散，再施加或刷新，最后处理周期事件。刷新保留效果实例及跳次，3000 ms 的旧到期通知必须复核最新结束时刻。驱散后同刻重施使用新实例，旧跳点失效，新首跳在 1000 ms 后。周期伤害调用 F1，持续治疗调用 F2。以 `(效果实例, 目标生命代次, 跳次)` 防重。大步补齐事件与逐步处理一致，倒地后停止旧效果。
- 单独测试一次直击，理论 40、盾 10、剩余生命 50，实际扣血 30。吸血 20% 只按 30 恢复 6，受 F2 上限约束。另测反伤 10% 只返 3。两项分开测试，仅原始直接伤害可触发，派生事件不能递归触发，也不能靠过量伤害放大收益。

<a id="game"></a>
## 6. GalaxyHaven 接入工单

仅在另行指定游戏接入时执行。先读 [GalaxyHaven 开发约定](../GalaxyHaven/AGENTS.md) 与 [游戏首页](../GalaxyHaven/README.md)。复用现有专用服、客户端和 Gameplay 边界。客户端传意图和显示反馈，服务端复核，禁止采信客户端给出的伤害、暴击、命中名单、时间窗与剩余资源。

| 批次 | 改动落点与顺序 | 通过标准 |
|---|---|---|
| FG0 · 旧路径对照，依赖 FT1 | 在 [GHTrainingTest.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingTest.cpp) 和开发构建用同一快照对照旧接口与 F1。新结果只记录差异。核对训练兽 `HitBy` 和玩家 `ReceiveCounterattack` 两条入口 | 旧路径仍唯一提交。20/25/35 普攻、30/60 重击、护甲反击 10/12、最后一击实际扣减和倒地零差异 |
| FG1 · 单击切换，依赖 FG0 | 在 [GHTrainingBeast.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingBeast.cpp) 先做权限、距离、遮挡和 `CanStrike` 检查，再预演 F1。现有 `TryAttack` 先 `OnStrike` 再 `HitBy`，应将可拒绝计算移到动作提交之前，`HitBy` 消费已验证结果。反击先检查 `attributes::evaluate` 状态再写一次 GAS 生命 | 无效输入不占动作、不加参与者。正常路径保留旧命中时机、击败广播、StateTree 中断、掉落与回安全点。取消双算，保留测试对照 |
| FG2 · 防御练习，依赖 FG1、FT2 | 先对训练兽反击接 F4。新增测试配置下的举盾动作和招架窗口，由 [动作组件](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp) 记录服务端起点。用角色所在星球的局部切平面判正面。格挡消耗只由服务端 GAS 提交一次，恢复沿用体力恢复入口 | 开关关闭时旧反击完全一致。开启后复现 F4 表格、前后方向、招架首尾、差 1 体力、提前取消、倒地和重生。两端看到相同防御结果，私人资源按原可见性同步 |
| FG3 · 多段招式，依赖 FG2 | 只为新招式增加有效段与命中集合，原普攻仍为即时判定。服务端按 F3 逐段扫掠并在真实接触处取 F4 快照。首轮沿用单训练兽，第二个目标用测试夹具，扩展多怪奖励另行设计 | 单招两段能打两次。同段多碰撞体只算一次。中途翻滚取消、丢失控制权、死亡、刷新或重发都不能补出旧伤害 |

**FG2、FG3 的首轮测试参数**　只在游戏开发自动化中使用，不写入库或正式配置。新增用例名建议为 `Guard` 和 `MultiHit`，不改变现有按键。

- FG2 以服务端批准举盾为 0 ms，持续 600 ms，前 100 ms 可招架，正面半角 60° 含边界。投影后任一方向长度为零按范围外处理。反击 12，护甲防御 2，格挡成本 10、减免 5000、削韧 6。分别重置状态测试 99 ms 招架零消耗、100 ms 格挡扣 5 血和 10 体力、600 ms 无格挡扣 10 血。体力 9 时破防扣 10 血，体力清零。初始无盾、韧性 6，失衡时取消举盾，先用状态与计数断言，不要求新增动画资源。
- FG3 新招式沿用 FT2 的时长和双段窗口。用训练兽做服务端目标，沿用当前可达性与遮挡判定，首轮用固定测试接触点验证时序。120 生命两段各扣 20，最终 80。若 180 ms 打断，最终 100。只在新招式的有效段生效，启动时不得另调一次旧的即时扣血。后续接入真实扫掠时复跑相同验收。

**接入时有四个容易出错的位置**

1. `Retaliate` 当前对翻滚相位使用闭区间 `[0.12, 0.82]`，疾步期间也免伤。保留两端点与预警名单。若改用 F4，把既有判定转换成 `evading`，仍记录当轮出招，避免重复判定。新招架窗用整数毫秒左闭右开。
2. [GHActions.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp) 的 `Check` 构造临时 Slot，实例号可为常量 1。使用角色生命代次加权威动作帧序号或独立的服务端攻击号。序号耗尽时拒绝新实例，不能回绕复用。训练兽用实例身份加 `Encounter()`。玩家在 `ReturnToLanding` 原地回血时也要更换生命代次。
3. [GHJourney.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) 继续处理同号同参重放、改参拒绝和过期请求。命中集合只管当前攻击。请求成功仅表示招式获准启动时，后续命中单独同步，不篡改已缓存的回执。
4. 新玩法的参战口径建议为实际扣血或吸盾大于零。仅闪避、招架或零伤害不新增资格，也不清除已有资格。击败时仍复核存活、距离、遮挡与营地归属。[GHJourneyService.cpp](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) 现有 `LastDefeat` 和个人抽取编号基于单训练兽遭遇，扩展多只怪物前必须把实例身份纳入奖励去重。

**复测**　在游戏仓库执行以下现有命令。FG2、FG3 另加开发自动化和双端断言，并在 `Tests/verify_journey.py` 登记，不能用旧场景通过代替新增用例。记录种子、服务端与双端日志目录、回执、动作序号、实际扣减和倒地次数。

```powershell
python Tests/check_layout.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Tests/verify_journey.py TrainingServer Guard MultiHit
python Tests/verify_journey.py Server FightAndLoot QuestTradeSkill Actions BeastAI
python Tests/verify_journey.py Actions --lag-ms 50
```

开发阶段用本地 GameTools 工作树。发布时才在确认库提交已推送后更新游戏的 `dependencies.yaml`，按游戏首页用干净检出运行锁定构建。若发现差异，先关闭新招式并恢复旧单击入口，停止接收新实例，结束或作废在途攻击后再切换。不得针对同一笔已提交伤害补跑旧逻辑。

<a id="verify"></a>
## 7. 接线、独立对照与复跑命令

### 7.1 由主 Agent 统一接线

| 文件 | 必须完成的改动 |
|---|---|
| [CMakeLists.txt](CMakeLists.txt) | 在 `gametools_module(Combat ...)` 保留 `damage.cpp`，分批追加 `modules/combat/src/strike.cpp`、`heal.cpp`、`hit_window.cpp`、`contact.cpp` 的完整相对路径。现有函数自动安装该模块 `include/` 并组装聚合库 |
| [tests/CMakeLists.txt](tests/CMakeLists.txt) | 在 Combat 条件内按 `gametools_test(combat.strike ../modules/combat/tests/strike_test.cpp Combat)` 同样注册 heal、hit_window、contact。示例用 `gametools_test(aggregate.combat_training ../examples/combat_training.cpp GameTools)` 等注册 |
| [examples/CMakeLists.txt](examples/CMakeLists.txt) | 按文件主名注册独立可执行目标和同名测试，显式链接第 5 节列出的组件。两处示例注册使用相同的 TARGET 条件。FT1/FT3 只要求 Combat，FT2 必须四个目标同时存在 |
| [tests/verification/CMakeLists.txt](tests/verification/CMakeLists.txt) | 在 `if(TARGET GameTools::Combat)` 内登记 `add_check(combat GameTools::Combat)` 和 `add_benchmark(combat GameTools::Combat)`。保留原有 `bench.p01` 的四组件条件 |
| [首页](README.md)、[Combat](modules/combat/README.md)、[示例](examples/README.md)、[独立验证](tests/verification/README.md) | 对应批次实现后再更新，写清状态归属、输入、取整、错误、复杂度、场景命令及实测环境。保留旧入口说明和已有建筑工作区变更 |

### 7.2 FV · 每批增量验收

- `tests/verification/checks/combat.cpp` 独立链接安装包。参考算法不得调用生产函数生成期望值。用非负整数的商和余数逐步缩放，例如 `(x / 10000) * bp + ((x % 10000) * bp) / 10000`。旧接口只在参数等价的子集上对照。F1 穷举攻击、防御、穿透各 0–4，暴击开关、倍率 10000/15000、抗性 0/2500/10000、格挡 0/5000/10000、生命与盾各 0–3，共 72,000 组。再加两分量置换、极值和非法尾项。
- F2 穷举上限 1–8、生命 0 至对应上限、治疗量 0–10，共 484 组。F3 固定时长 8 ms，枚举端点 0–8 的空表、单窗和双窗，共 247 张合法表。每表取 45 组 `from_ms <= to_ms`，共 11,115 组。按毫秒比较段号、连续区间及顺序，检验换步长后既不漏也不重复。
- F4 遍历六个开关的 64 种组合、体力为成本减一/相等/加一、韧性及生命零点，用第 4 节真值表独立对照。所有拒绝用例核对原值及缓冲区哨兵。输出样本数，失败打印可复现输入。Release 用明确的失败返回码，不能只靠会被移除的 `assert`。
- `tests/verification/benchmarks/combat.cpp` 复用 [benchmark.hpp](tests/verification/benchmarks/benchmark.hpp)。同机 Release，每样本 128 次，预热 32 轮、采样 501 轮，核对校验和，报告中位数、P95、普通 new 次数和 CPU/编译器。保留旧 `resolve_hit` 对照，测 F1 的 1/4/16 项、F2 的满血与有效治疗、F3 的 0/2/16 段、F4 的命中/招架/破防。预建输入与输出，隔离计时和校验。目标热路径普通 new 为 0，注明该统计的覆盖限制。时间只做同机比较，无跨机器固定阈值。

### 7.3 可复跑命令

在 GameTools 根目录运行 PowerShell。需要 CMake 3.20+、C++20 工具链，全量独立验证还需 Python 3。下列函数让任一失败立即停止。主脚本本身依次做配置、编译、CTest 和安装，外部项目只读安装包。

```powershell
function Invoke-CombatTool {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program $Arguments 失败" }
}
function Test-CombatInstall {
    param([string]$Suffix, [string]$Config = 'Release', [switch]$Verify)
    $platform = if ($IsLinux) { 'Linux' } else { 'Win64' }
    $prefix = "$PWD/out/$platform"
    if ($Suffix) { $prefix += "/$Suffix" }
    $package = "$prefix/$Config/lib/cmake/GameTools"
    if (!(Test-Path -LiteralPath "$package/GameToolsConfig.cmake")) { throw "缺少安装包 $package" }
    $sources = @('examples')
    if ($Verify) { $sources += 'tests/verification' }
    foreach ($src in $sources) {
        $dir = "build/combat-$($src.Replace('/','-'))-$Suffix-$Config"
        Invoke-CombatTool cmake @('-S',$src,'-B',$dir,"-DGameTools_DIR=$package","-DCMAKE_BUILD_TYPE=$Config")
        Invoke-CombatTool cmake @('--build',$dir,'--config',$Config,'--parallel','1')
        Invoke-CombatTool ctest @('--test-dir',$dir,'-C',$Config,'--output-on-failure','--no-tests=error')
    }
}

# F0 只用现有用例。其余批次在当前实现上先复跑这两组。
Invoke-CombatTool cmake @('-DONLY=Combat','-P','build.cmake')
Test-CombatInstall 'combat-only'
Invoke-CombatTool cmake @('-DONLY=Attributes,Combat,Skill,Action','-P','build.cmake')
Test-CombatInstall 'attributes-combat-skill-action-only'
```

以下沿用上面的函数。FV 接线后再加 `-Verify`。原 Combat 单模块安装包没有独立验证项，不能把零测试当作通过。

```powershell
# 每批验收，先完成上面的两组安装
Test-CombatInstall 'combat-only' -Verify
Test-CombatInstall 'attributes-combat-skill-action-only' -Verify
Invoke-CombatTool ctest @('--test-dir','build/combat-tests-verification-combat-only-Release',
    '-C','Release','-R','^(check|bench)[.]combat$','-V','--no-tests=error')

# 检查模块关闭、缺少联合依赖和 Debug
Invoke-CombatTool cmake @('-DONLY=Attributes,Skill,Action','-P','build.cmake')
Test-CombatInstall 'attributes-skill-action-only'
Invoke-CombatTool cmake @('-DONLY=Attributes,Combat','-P','build.cmake')
Test-CombatInstall 'attributes-combat-only'
Invoke-CombatTool cmake @('-DONLY=Attributes,Combat,Skill,Action','-DCONFIG=Debug','-P','build.cmake')
Test-CombatInstall 'attributes-combat-skill-action-only' 'Debug' -Verify

# 阶段交付
Invoke-CombatTool cmake @('-P','build.cmake')
Test-CombatInstall '' -Verify
Invoke-CombatTool cmake @('-P','tests/build_regression.cmake')
```

核对实际测试名。旧 `combat.damage`、`aggregate.combat_damage` 和两组件的 `aggregate.equipped_hit` 仍应出现。P0 相对旧基线应新增 3 个单测、1 个聚合示例、1 个安装示例。P1 增加 1 个单测，四组件齐备时再增加 FT2 的两种示例测试。FV 的 `check.combat` 与 `bench.combat` 单独计数。缺任一适用项都不能算通过。

关闭 Combat 时确认没有该模块的头、静态库、导出目标和测试。缺 Action 或 Skill 时不注册 FT2。检查安装目录中仅有已实施的头。全量安装时复跑 `bench.p01`，不能用一次历史计时推算联机性能。

<a id="log"></a>
## 8. 交接记录

### 制定方案时已验证的旧基线

2026-12-19，GameTools `f1b69f8` 工作树，已有建筑战损相关未提交改动。平级 GalaxyHaven `b57376a` 仅只读核对调用。开工时用 `git status --short` 和 `git log -1` 重新确认版本，不按旧提交覆盖当前文件。

Win64 Release，CMake 3.31.8，Visual Studio 2022，MSVC 19.38.33145。沙箱内并行 MSBuild 停滞后，在获准的环境中按第 7 节脚本重跑成功。外部示例使用单并发构建。

| 已有模块 | 构建与 CTest | 安装前缀 | 从安装包编译并运行示例 |
|---|---|---|---|
| Combat | 2/2 通过 | `out/Win64/combat-only/Release` | 1/1 通过 |
| Attributes、Combat、Skill、Action | 9/9 通过 | `out/Win64/attributes-combat-skill-action-only/Release` | 5/5 通过，含 equipped_hit |

上述计数仅覆盖原代码。F0 在实施前重新执行了这四组 CTest。

### 2026-12-19 · GameTools 实施记录

| 批次 | 实现状态 | 验证状态 | 交付内容 |
|---|---|---|---|
| P0 · F1/F2/F3/FT1/FV | 已实现 | 通过 | [混合命中](modules/combat/src/strike.cpp)、[治疗](modules/combat/src/heal.cpp)、[有效段](modules/combat/src/hit_window.cpp)及各自头和单测。[训练场](examples/combat_training.cpp)对照原有扣血和倒地 |
| P1 · F4/FT2/FV | 已实现 | 通过 | [防御](modules/combat/src/contact.cpp)、[双目标回放](examples/combat_sequence.cpp)。验证跨帧、暂停、打断、重放、版本失效、生命换代及同刻击败 |
| P2 · FT3 | 已实现为调用方示例 | 通过 | [周期与触发](examples/combat_effects.cpp)验证 4 次灼烧剩 9 血、过期、驱散重施、治疗封顶、吸血与反伤不递归 |
| 调参预览 | 已实现为命令行示例 | 通过 | [combat_preview](examples/combat_preview.cpp) 支持 24 个具名参数，回显输入和结果。自动测试覆盖格挡、招架、破防、窗口右端点及越界参数 |
| FG0–FG3 | 已接入平级游戏工作树 | 见下方联机记录 | 单击切换、反击、举盾和双段练习。保留依赖锁和 UE 资产 |

**调参约定**　公开接口只保留基点单位、倍率范围、分量上限和计算规则。招式数据、费用、时长、触发比例在调用方。FT2 的 `Tuning` 在每次回放开始时按值复制，FT3 的 `Rule` 控制每种效果。固定快照下只改第一段起点、费用和格挡减免，第二份回放的甲剩血从 35 变为 40，乙从 50 变为 30，攻击者剩余体力从 0 变为 10。原回放结果不变。

**Win64 验证**　在 `f1b69f8` 加现有工作树上使用上述 MSVC 工具链，按第 7 节的 `cmake -DONLY=... -P build.cmake` 及 `cmake -P build.cmake` 逐组运行。示例和独立验证从各自安装前缀配置，外部构建用 `--parallel 4`。首次合并 P0 时单模块 6/6、安装示例 2/2，四模块 13/13、安装示例 6/6。以下为合入防御、回放、效果和预览后的结果。

| 模块 | 配置 | 库内 CTest | 安装包示例 | 独立对照与计时 |
|---|---|---:|---:|---:|
| Combat | Release | 13/13 | 4/4 | 2/2 |
| Attributes,Combat,Skill,Action | Release、Debug 各一次 | 各 21/21 | 各 9/9 | 各 3/3 |
| Attributes,Skill,Action | Release | 6/6 | 3/3 | 未运行，已检查无 Combat 头、库和导出目标 |
| Attributes,Combat | Release | 16/16 | 6/6 | 未运行，缺少 Action 和 Skill 时未注册 FT2 |
| 全量 | Release | 67/67 | 29/29 | 24/24 |

[独立检查](tests/verification/checks/combat.cpp)通过 72,000 组攻击、484 组治疗、247 张窗口表的 11,115 个时间步、7,050 组短缓冲区、6,912 组防御及额外边界项。[单线程计时](tests/verification/README.md#角色战斗)中 1/4/16 项混合命中中位数 30.47/48.44/116.41 ns，完整单分量防御判定约 31–32 ns，普通 new 计数均为零。全量安装的旧 `bench.p01` 单击校验和仍为 9600。未测引擎碰撞、网络开销和实机操作手感。

**补充验证**

- 按 [示例说明](examples/README.md#战斗调参和回放)构建 `build/combat-demo`，5 个战斗示例全部通过。读取预览器回显的全部 24 项参数，对照重放格挡、招架、破防、修改减免和挥空 5 组输入，输出一致。另测非法招架时长、未知字段、整数溢出、非法开关、数字尾随字符和接触超时，均以非零状态退出。
- Win64 运行 `cmake -P tests/build_regression.cmake` 通过。脚本验证构建缓存、快速浮点、逐个关闭 15 项组件、同目录重装和安装包消费。单独关闭 Combat 时 23 个外部用例通过。
- WSL Ubuntu 24.04、GCC 13.3、CMake 3.28.3 下运行 `cmake -DONLY=Attributes,Combat,Skill,Action -P build.cmake`，Release 21/21 通过。安装后从 `out/Linux/attributes-combat-skill-action-only/Release` 配置 `examples` 和 `tests/verification`，分别通过 9/9、3/3。首次调用脚本未正确传入示例源目录，改用显式路径后通过。Linux 未跑全量及 Debug。
- GCC `-std=c++20 -Wall -Wextra -Wpedantic -Werror -fsyntax-only` 首次提示 FT2 日志缺少显式初始化，补齐后复查战斗实现、单测、示例及独立验证源文件全部通过。六个含 Combat 的安装目录均已核对五份公开头与当前源码一致。

### 2026-12-19 · GalaxyHaven 接入记录

在 GalaxyHaven `5dd36fe` 和 GameTools `fab1214` 的本地工作树联调，保留游戏仓库已有的按压、松开与预输入变更。Win64 Development，UE 源码引擎，Visual Studio 2022，MSVC 工具链目录 `14.44.35207`。

- FG0 先让旧接口唯一提交，在两处实际入口记录差异。专用服 `P01-Server-9gfztgf6` 通过，未记录差异。保留 [GHTrainingTest.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingTest.cpp) 的 28 组新旧对照，覆盖三段普攻、两档重击、两种护甲、非致命、刚好致命、过量和已倒地。
- FG1 [GHTrainingBeast.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingBeast.cpp) 在动作提交前完成单击预演，反击读取防具后只结算一次。新增参战者必须实际扣血或吸盾。参战和预警绑定角色与生命代次，倒地仍交由 StateTree 和原击败广播处理。
- FG2 [GHTrainingRules.h](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Combat/GHTrainingRules.h) 集中练习数值。[动作组件](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp) 按权威起点计时，公开反馈保留轮次、动作序号、结果和实际扣血。体力仅同步本人，恢复复用 [GAS 计时器](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Abilities/GHAbilities.cpp)。韧性按生命代次初始化，当前没有自动回韧。
- FG3 [GHTrainingActions.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingActions.cpp) 只在新招执行期间推进有效段。按攻击者生命、权威动作帧、目标弱引用与遭遇代次记录各段命中。闪避先结算切换时刻左侧，失控与倒地直接撤销。[服务端入口](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) 复核双方身份，沿用[旅程回执](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp)。[客户端用例](../GalaxyHaven/Source/GalaxyHavenClient/Private/Tests/CombatNetworkTest.cpp) 和[联调脚本](../GalaxyHaven/Tests/verify_journey.py) 对照三端动作序号、地表和两端分工。

**回归与调参**　游戏目录下执行 `python Tests/check_layout.py` 通过 12 项，`python Scripts/workspace.py build tools` 通过 GameTools 67 项和游戏侧 4 项。通过 `python Scripts/workspace.py build editor` 构建联调用编辑器。首次链接遇到另一组 UE 进程占用文件，由构建工具等待释放后成功，无需关闭其他会话。

复查时发现，拒绝新招前推进已有攻击可能提前造成伤害，尾帧先换装或骑乘也可能漏掉第二段。修复后覆盖了 101 毫秒拒绝举盾、301 毫秒保护尾帧和 180 毫秒闪避。普通服忽略练习调参，未举盾时无效格挡参数也不能阻止反击。练习服启动时将格挡消耗改为 3、每段威力改为 25，起手后恢复默认值，当次仍扣 3 体力、两段仍扣 50 血。另以 `-ini:Game` 临时覆盖首页示例，用 `get GHTrainingRules Guard` 和 `get GHTrainingRules MultiHit` 读回消耗 8、威力 25 及原有时序，见 `Saved/Logs/Combat-tuning.log`。

**联机记录**　游戏目录下运行 `python Tests/verify_journey.py Server TrainingServer Guard MultiHit FightAndLoot QuestTradeSkill Actions BeastAI --port 8677`。星球种子 2026，目录均相对 GalaxyHaven 的 `Saved/Logs/`。纯服仅有 `Server.log`，联机场景另有 `Client1.log`、`Client2.log`。

| 场景与日志目录 | 结果 |
|---|---|
| `P01-Server-pl8mdyau` | 不开练习，5 项通过。关闭时即使指定反击 100、防御 0，原有护甲反击仍只扣 10 血 |
| `P01-TrainingServer-jjj4xkb5` | 练习开启，毫秒边界、方向、破防、失衡、倒地换代、双目标、遮挡、长帧与取消通过。动作 74 仅命中第一段，剩 100 血。动作 80 实扣 1，训练兽倒地一次，刷新后未补第二段 |
| `P01-Guard-oytkp_fy` | 请求 5 成功，动作 3，反击轮次 1，双方均为 Blocked、实扣 5、剩 95、倒地 0 次。本人剩 90 体力，旁观者看不到扣费 |
| `P01-MultiHit-xyl001ot` | 请求 3，动作 1，段 0/1 各扣 20，剩血 100/80，倒地 0 次。同号请求回执 `replay=1`，动作序号、业务版本与最终生命不变 |
| `P01-FightAndLoot-06zkvlap` | 攻击者出手 6 次，旁观者 0 次，个人掉落和旁观者隔离通过 |
| `P01-QuestTradeSkill-kqyhfozh` | 两人各命中 3 次，交单、交易和技能通过 |
| `P01-Actions-jy5sxc9e` | 主动方命中 4 次，旁观者 0 次，蓄力、连段、打断和回执通过 |
| `P01-BeastAI-26i2xif4` | 两端均记录反击 2 次、双方生命 80/100、遭遇代次 2、刷新时间 7.98 秒 |
| `P01-Actions-4271nlo3` | 另跑 `python Tests/verify_journey.py Actions --lag-ms 50 --port 8677`，三端均确认发包延迟 50 毫秒，双方仍为 4/0 次命中 |
| `P01-TransactionReplay-p08r7obb`、`P01-Traversal-njj4jf2n` | 补跑 `python Tests/verify_journey.py TransactionReplay Traversal --port 8677`，重放、同号改参、过期请求以及本地与远端翻滚通过 |

普通服 5 项、练习服 1 项、9 轮联机的 18 条客户端自动化结果全部成功。各联机现场均核对专用服和两个独立客户端，地表网格校验值一致，为 `2d8891fe`。另执行 `python Scripts/workspace.py build server` 和 `python Scripts/workspace.py build client`，独立目标均编译链接成功。运行验证用编辑器专用服和离屏图形客户端，未打包部署，未测引擎碰撞扫掠开销或人工操作手感。

**范围**　首轮仅在开发自动化专用服以 `-GHCombatTraining` 开放新意图。未新增正式按键、动画、真实武器轨迹扫掠或多怪奖励。第二目标仅用于专用服夹具。发布前仍须推送配套 GameTools 提交，更新游戏依赖锁并用干净检出验证。
