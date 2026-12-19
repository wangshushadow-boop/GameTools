# GameTools P0 / P1 规则设计与 Agent 任务书

**交接 · 2026-12-19（本机日期）**　九个规则模块、组合示例和 GalaxyHaven 的营地玩法已落入两个本地工作树。先看[第 8 节的实施与验证记录](#delivery)和[游戏操作说明](../GalaxyHaven/README.md#公共营地与个人工单)。第 1–7 节保留原始分工与验收口径。

**设计时基线**　GameTools `ef34bc4`、GalaxyHaven `02b9157` 及调研时的工作树。原五模块 Win64 Release 基线 CTest 18/18、安装包示例 9/9 通过。另有第 6 节的 4 项独立兼容性试验。

**建议先派 F0，再并行派 P0 的四张卡。** 规则库先交付可独立运行的示例。第一轮游戏联机目标是把 2 份木材加工成 1 块木板，用木板和金属制作勘探背包，穿上后多出 2 格，满包时领料或卸装不会丢东西。第二轮打通采集、击败、交单、交易和学习技能。两轮都允许在现有共享星球上用测试设施验收。

[派工与依赖](#dispatch) · [规则约定](#contract) · [P0](#p0) · [P1](#p1) · [游戏集成](#game) · [开源选型与试验](#oss) · [构建与验收](#verify)

<a id="dispatch"></a>
## 1. 如何派工

### 可直接交给主 Agent 的指令

> 阅读两个仓库的 AGENTS.md、根 README、目标模块 README 和本计划。先报告当前实现与基线的差异。按本次指定的任务编号执行，未指定批次时先做 F0、C1、A1、E1、B1R 和 I0，在 GameTools 内交付 P0。可让多个 Agent 并行处理无依赖的卡，每张卡只有一位写入者。主 Agent 独占构建清单、安装、第三方依赖、公共文档和跨模块验收。完成一批就编译、运行 CTest、安装并从安装包消费，按第 7 节交付结果。不要为未完成的模块注册空目标。游戏集成批次单独指定。保护现有工作树，不改历史 docs/，不自动提交、推送或修改依赖锁。

**后续批次可直接追加的指令**

- “执行 P1 规则库批次，分派 R1、S1、Q1、M1、L1，主 Agent 完成 I1 和完整模块矩阵。”
- “执行第一轮游戏集成 G0、G1、G3 的工单与制作、G4 的基础战斗。先用测试材料和固定伤害验证，不依赖 P1。”
- “执行第二轮游戏集成，G0 更新接入清单，完成 G2、G3 采集、G4 疾步、G5、G6，跑完第 7 节一服双端验收。”

**单卡派工模板**

> 执行 PLAN-p0-p1.md 中的「任务编号」。先读第 2 节和对应卡片，只写归属目录与指定示例。按第 7 节补单测并自行验证，报告 API、测试名、拒绝时状态、边界、依赖和未验证项。共享文件只向主 Agent 提交所需变更清单。发现需要另一卡新增接口时先报告，并用普通输入样例继续本卡。

### 分批与写入权

| 批次 | 卡片与可并行关系 | 交付条件 |
| --- | --- | --- |
| 准备 | F0 主 Agent 独立负责，其他人可先读代码与写测试向量 | 确定整数检查、模块命名、共享文件所有者和测试目录 |
| P0 | C1 合成、A1 属性、E1 装备、B1R 战斗可同时做 | 四个单模块单测通过。B1R 是角色战斗，避免与已有建造 B1 混淆 |
| I0 | 主 Agent 合并 P0，做两个组合示例 | 制作与换装、属性与伤害均可从安装包运行 |
| P1 | R1 采集、S1 技能、Q1 任务、M1 交易、L1 掉落可同时做 | 五个独立模块通过。人手充足可在 F0 后提前做，尤其 R1、M1 |
| I1 | 主 Agent 组合 P0 与 P1 | 第 7 节账目、失败与重放用例通过 |
| 游戏 | G0、G1、G2 可分工，G3–G6 按第 5 节依赖执行 | 每条联机链路一个专用服务端、两个独立客户端，保留日志 |

三个子 Agent 时，第一轮分配 C1、A1、E1，主 Agent 做 B1R 和合流。第二轮分配 R1、Q1、M1，主 Agent 做 L1，先完成者接 S1。**依赖只出现在组合调用处。** 战斗接收已经计算好的攻击值，任务接收已确认的进度事件，二者无需等属性或战斗代码合入。

| 卡 | CMake 组件 | 模块目录 | 头文件、源文件与单测的共同主名 | 主要接口 |
| --- | --- | --- | --- | --- |
| C1 | Crafting | `crafting` | `recipe` | `plan_recipe` |
| A1 | Attributes | `attributes` | `value` | `evaluate` |
| E1 | Equipment | `equipment` | `loadout` | `plan_change` |
| B1R | Combat | `combat` | `damage` | `resolve_hit` |
| R1 | Resource | `resource` | `harvest` | `plan_harvest`、`check_respawn` |
| S1 | Skill | `skill` | `eligibility` | `check_learn`、`check_cast` |
| Q1 | Quest | `quest` | `progress` | `advance` |
| M1 | Economy | `economy` | `trade` | `quote`、`plan_settlement` |
| L1 | Loot | `loot` | `draw` | `total_weight`、`select_entry` |

单卡拥有 `modules/<目录>/{README.md,include/gametools/<目录>/<主名>.hpp,src/<主名>.cpp,tests/<主名>_test.cpp}` 和 `examples/<目录>_<主名>.cpp`。目录不存在时新建。移除本模块已被真实文件替代的占位 .gitkeep，安装产物不得包含占位文件。示例只使用公开 API，退出码可判定成败。

**F0 的具体工作**　核对 [模块清单](cmake/Modules.cmake)、[目标定义](CMakeLists.txt)、[测试注册](tests/CMakeLists.txt) 以及 [构建回归](tests/build_regression.cmake)。按第 6 节准备 SafeInt 私有头与声明，先用一个最小消费程序验证。明确对模块实现提供的私有包含名 `<SafeInt.hpp>`。不建立公共基类、资产系统、全局事件总线或新的共享动态库。Random123 属于游戏侧 G2，F0 不引入。

<a id="contract"></a>
## 2. 共同契约

设计依据为 [GameTools 模块约定](README.md)、[GalaxyHaven 当前进度](../GalaxyHaven/README.md)、[首次出航](../GalaxyHaven/docs/first-journey.md)、[战斗与任务](../GalaxyHaven/docs/adventure.md)、[经济与工单](../GalaxyHaven/docs/economy.md) 和 [公共资源](../GalaxyHaven/docs/world.md)。下文未在这些文件中确定的公式、范围与数值均为本方案 v1 建议，便于先实现并写出一致的测试。

- **库边界**　C++20，命名空间 `gametools::<目录>`。模块互不包含，现有 [Inventory](modules/inventory/README.md) 也由调用方组合。公开 API 用具名结构、`enum class`、`std::span` 和 `[[nodiscard]] ... noexcept`。不暴露引擎、第三方类型、异常、分配器或拥有外部生命周期的返回视图。
- **输入与输出**　输入只读，单值和固定小结果按值返回。变长结果由调用方提供不与输入重叠的输出区。先完整检查，再写结果。空间不足返回 `BufferTooSmall` 和所需长度，缓冲区保持原样。错误结果除诊断外不可提交。多项缺料是 C1 明确允许返回的诊断。空输入是否有效按每卡定义。
- **数字与编号**　下文 i32、i64、u32、u64 为固定宽度整数。材料数量 i32，正值表示数量，增量有符号。金额 i64，非负，单位为最小货币单位。比例采用基点，10,000 表示 100%。索引从 0 开始，实例 ID 用非零 u64。库内不预留材料枚举值，游戏做稳定 ID 与数组索引的映射。
- **算术**　先验证范围，再做受检的加、减、乘和窄化。可证明安全的计算直接提升到 i64。对没有静态上界的中间值使用第 6 节的布尔检查函数。避免先溢出再判断。非负数整除向下取整。除明确饱和外，超范围返回 `Overflow`。不依赖浮点环境、编译器专属的宽整数或容器迭代顺序。
- **时间与随机**　时间参数使用非负 i64 仿真毫秒，均来自同一服务端时间轴，由调用方从游戏秒数转换。库不读系统时钟，不推进计时器，不保存种子。掉落传入区间内整数，暴击传入已判定的布尔值。游戏维护算法版本、实例、来源和事件去重。
- **一致性**　同一输入同一结果。每卡仅定义用到的状态，先判参数/快照非法，再判计算溢出，最后判业务条件，具体冲突顺序见各卡。预览与复核共用算法，提交前重读权威状态。多步交易在调用方副本上处理，任何一步拒绝都不改变真实库存、钱包、进度、版本或事件。
- **测试要求**　每卡至少覆盖成功、拒绝、边界和拒绝后状态不变。比较输入、输出哨兵和调用方快照，不能只断言错误码。Release 测试不要依赖会被 `NDEBUG` 移除的断言。所有热路径记录输入规模、耗时和分配情况，未测写明原因。

<a id="p0"></a>
## 3. P0 任务卡

### C1 · 合成与生产

基于 [Crafting 草案](modules/crafting/README.md) 和 [批量库存接口](modules/inventory/include/gametools/inventory/batch.hpp)。只计算一张配方的一批物料，不拥有机器、库存和工单。

- `plan_recipe(inputs, outputs, batches, available, lines) → RecipeResult`。配方行是 `{index:u32, units:i32}`，可重复。`available` 是 i32 数量表。结果 `{status, required_size}`，每个库存索引对应一行 `{consume, produce, missing}`，三者均为 i32。调用方已把物品类型映射到稠密索引，独立装备可用产物索引表示，实例化留给游戏。
- 两侧配方均非空，批数、单行数量为正，库存非负，索引合法。先分别合并同类需求和产出，再乘批数。逐项 `missing = max(consume - available, 0)`。禁止用本批产出来抵扣开工所需原料。缺任意原料返回 `InsufficientMaterials` 和完整诊断表，禁止提交。输出不足时先报告表长。
- 建议按配方行数做输入校验后，以索引为外层扫描两侧配方，两趟计算分别验证与写出，无堆分配。首版适用于小表。若大表计时不佳，再引入调用方暂存区。不要以失败时清零输出区代替不变性。
- **手工制作**在库存副本先全额扣料，再检查产物容量与空格。**机器加工**开工只扣料，冻结本次产物和配方版本，完工后单独领取。两个流程由 G3 区分。
- **验收**　同料输入 1+2，批数 2，库存 5，返回需求 6、缺 1。库存 6 时通过。产出同类 2+1 得 6。输入 2、输出 3 的同一物品，库存 1 仍拒绝。末行越界、零批次、`INT32_MAX × 2` 和短缓冲区均不写结果。工单满包待领由 I0/G3 验证。

### A1 · 属性计算

- `evaluate(base, modifiers, min_value, max_value) → {status, value}`。一次算一个属性，基础值、上下限、修正值均为 i32，`0 ≤ min_value ≤ max_value`，`base ≥ 0`。每项为 `{kind:Flat | RateBp, amount:i32}`，可负。修正来源、属性 ID、持续时间、同源覆盖由游戏处理。
- 分组累加固定项和基点项，得到 `raw = max(0, base + ΣFlat)`、`rate = max(0, 10000 + ΣRateBp)`。计算 `floor(raw × rate / 10000)`，最后夹到上下限。i64 受检中间值，最终夹取后再转 i32。限制修正条数不超过 `UINT32_MAX`，确保 i32 分组和与输入排列无关。非法种类或范围拒绝，不因数值过大跳过溢出检查。
- **验收**　100 加 20，再加 2500 基点得到 150，上限 140 时为 140。空列表得基础值再限幅，速率合计 −10000 得 0，交换顺序不变。构造大固定项和大倍率触发乘法溢出。卸装后从基础值重算，穿脱一百次不得累积。最大生命降低后当前生命如何裁剪由游戏负责。
- **集成约束**　装备提供的长期固定加成可用本卡算出基础属性。交给 GAS 后，同一来源不得再授予同一加成。战斗读取最终的攻击、防御快照。生命和体力的实时值只保存在游戏中。

### E1 · 装备槽与冲突替换

基于 [Equipment 草案](modules/equipment/README.md)。同一实例占多个槽时只传一条记录。

- `plan_change(equipped, allowed_slots, request, removed_ids) → {status, count, occupied_after}`。记录 `{instance:u64, slots:u64, groups:u64}`。`slots` 是本次选定的占位掩码，非零且为允许槽位的子集。`groups` 按位表示互斥组，0 表示无限制。请求区分穿上指定记录与按 ID 卸下。游戏在调用前校验物品是否拥有、可选槽和实际配置。
- 拒绝重复实例、现状槽位重叠、互斥组冲突以及非法掩码。穿戴时替换所有与新件占位或互斥组相交的旧件，按快照顺序返回待卸 ID，每件仅一次。同一 ID 同配置已穿返回 `Unchanged`，同一 ID 不同配置拒绝。卸下不存在的 ID 返回 `NotEquipped`。新占位由保留件与新件合并得到。
- **验收**　主手 01、副手 10，换双手 11 时卸两件，其他部位不变。互斥组可跨槽排斥。一个双手件被替换时仅返回一个 ID。测试第 63 位、空装备、短输出区、损坏快照。容量与腾位由 I0/G1 在最终布局上检查，失败不卸装、不撤加成。

### B1R · 单次命中结算

基于 [Combat 草案](modules/combat/README.md)。首版只覆盖角色直接伤害。建筑、体素和接头仍用既有破坏管线。

- `resolve_hit(attack, defense, critical, critical_bp, resistance_bp, hp) → {status, damage, applied, hp_after, downed_now}`。攻击、防御、当前生命均为非负 i32。暴击倍率为 10000–100000 基点，减免为 0–10000 基点，非法参数拒绝。是否命中、能否攻击、暴击概率判定属于游戏。
- `base = max(attack - defense, 0)` → `amplified = floor(base × (critical ? critical_bp : 10000) / 10000)` → `damage = floor(amplified × (10000 - resistance_bp) / 10000)`。中间值和理论伤害用 i64。`applied = min(hp, damage)`，`hp_after = hp - applied`。仅 `hp > 0` 且新生命为零才报告本次倒地。零生命再次命中不产生新事件。
- **验收**　攻击 100、防御 20、暴击 15000、减免 2500 得 90，生命 60 只扣 60。基础伤害 3、暴击 15000、减免 3000 得 2，锁定两次取整。满减免、过量防御、零生命、最大攻击十倍、非法倍率均测试。预览与服务端对同一输入逐字段一致。

<a id="p1"></a>
## 4. P1 任务卡

### R1 · 有限资源点

- `plan_harvest(remaining, requested, yield_per_unit, free_capacity) → {status, taken, produced, remaining_after, depleted_now}`。参数 i32，余量与可容纳数量非负，申请量和单位产量为正。单点单产物。`taken = min(remaining, requested)`，允许采完最后不足的一份批量请求。产物乘法溢出、整批放不下或已耗尽分别返回 `Overflow`、`NoCapacity`、`Depleted`。容量不足不做部分发奖。
- `check_respawn(remaining, maximum, depleted_at_ms, delay_ms, now_ms) → {status, remaining_after, respawned}`。最大量为正，余量在 0 至最大量内。非空点不补量。空点要有有效耗尽时间且不晚于当前，`now_ms - depleted_at_ms ≥ delay_ms` 才一次恢复到最大量。零延迟当次检查可恢复，不补发多轮。服务器在成功耗尽时记录时刻，在刷新时更新点位代次。
- **验收**　余 3、申请 5、单位 2 得 6，容量 5 则全拒。耗尽后 999/1000 ms 两侧和相等值，提前时间、重复检查、极大时间。两人抢最后一份由 G3 验证。矿洞实际采样和坍塌无新增收益沿用现状，避免叠加一次 R1 奖励。

### S1 · 技能学习与释放资格

- `check_learn(known, prerequisites_met, price, balance) → {status, debit}`。金额为非负 i64。按已学、前置未满足、余额不足的顺序拒绝，扣款建议为 0。通过只返回成本，不写钱包。免费学习合法。
- `check_cast(known, blocked, available, cost, cooldown_remaining_ms) → {status, spend, wait_ms}`。资源和成本用非负 i32，剩余时间为非负 i64。依次检查未学、被限制、冷却中、资源不足。冷却为 0、资源恰好足够可施放，只有成功返回建议消耗，冷却中返回剩余时间。支持无消耗动作。
- **验收**　余额 10、价格 10 通过，重复学习不收费。未学与冷却、禁用与缺体力同时出现时按上述顺序返回。冷却 1/0 ms、资源差一、负输入拒绝。疾步位移、冷却计时、实际扣体力和预测撤销由 G4 使用引擎完成。若 GAS 已执行消耗，不得再手扣 `spend`。

### Q1 · 委托进度与交付

基于 [Quest 草案](modules/quest/README.md)。首版一单一个计数目标，重复委托由游戏分配新实例。

- `advance(target, state, event) → {status, next, became_ready, claim_requested}`。目标为正 i32。状态为 `Available(0) → Active(0…target-1) → Ready(target) → Claimed(target)`。拒绝非法状态与计数组合。接单只允许 Available，进度只允许 Active 且增量为正。用 `min(delta, target - current)` 饱和增加，首次达标才置 `became_ready`。
- 交付只允许 Ready，返回候选 Claimed 和一次发奖意图。只有游戏把奖励、交付材料与新状态同时提交，候选状态才生效。Ready/Claimed 再收到进度返回原状态，无第二次转换。未达标或已交付时申请交单拒绝。对同一事件的重发必须由游戏在调用前去重，饱和计数不能代替去重。
- **验收**　目标 3，进度 1 加 `INT32_MAX` 只到 3。接取前击败不计，重复接单不清进度，奖励失败仍能从 Ready 重试，已领后不能再领。首单参与资格按同队、同场、有效参与筛选，游戏逐人投递。材料交付任务需在提交时复核并扣料。

### M1 · 报价与交易

基于 [Economy 草案](modules/economy/README.md)。先实现单商品、单货币、卖方承担费用的报价。商店买入和卖出使用各自单价，方向由游戏确定。

- `quote(unit_price:i64, quantity:i32, fee_bp:i32) → {status, buyer_pays, seller_gets, fee}`。价格非负，数量为正，费率 0–10000。总额 `gross = price × quantity`。费用按整单向下取整，以 `(gross / 10000) × fee_bp + (gross % 10000) × fee_bp / 10000` 避免临时乘积溢出。买方付 gross，卖方收 gross 减 fee，二者差额等于 fee。
- `plan_settlement(price, quantity, fee_bp, buyer_balance, seller_balance)` 内部复算报价，返回明细及双方新余额。余额均为非负 i64，余额不足或入账溢出拒绝。无限供给的 NPC 由游戏只用 `quote` 并检查玩家一侧，不用无限余额哨兵。报价不锁定价格，不提交库存。
- **验收**　单价 101、数量 3、费率 250，支出 303、实收 296、费用 7。覆盖 0 和 100% 费率、零价、零数量、`INT64_MAX` 全额费、乘积溢出和卖方溢出。买方差一、物品不够、背包放不下、过期确认均保持原账。

### L1 · 权重掉落

- `total_weight(weights:u32[]) → {status, total:u32}`，`select_entry(weights, ticket:u32) → {status, index}`。首版一次选一条，返回表中索引。权重允许 0，空表、全零、总和超过 `UINT32_MAX` 或票号不在 `[0,total)` 时拒绝。全表先验证，包括命中条目之后的尾部。按配置顺序累加，选择第一个累计和严格大于 ticket 的条目。
- 无掉落是游戏配置中的显式条目。多次抽取先按有放回处理，每次由 G2 提供独立票号。产物数量和个人归属由游戏解析。库不接收玩家 ID、随机种子或时间。小表线性扫描，无需缓存或堆分配。
- **验收**　权重 `[0,2,3,0,1]` 的票 0…5 对应索引 `[1,1,2,2,2,4]`，6 拒绝。枚举小表所有票号，各项次数严格等于权重。测试单个最大权重、尾部溢出、零权重洞。满包保留原奖励，重试不重抽，个人掉落与公共资源互不影响。

<a id="game"></a>
## 5. GalaxyHaven 集成与并行边界

本节是游戏仓库的后续派工。先在 [共享星球](../GalaxyHaven/README.md) 做联机验证。遵循 [游戏约定](../GalaxyHaven/AGENTS.md)，暂缓持久化，不增加单机分支。跨星球旅行、私人星球归属、好友权限、离线生产和玩家市场不在九卡内。跨进程恢复与重登保留资产仍是首次出航的后续验收项。

### 独占文件与前置条件

| 卡 | 前置 | 写入范围与完成条件 |
| --- | --- | --- |
| G0 构建与提交约定 | 对应 I0 或 I1 已合流 | 游戏主 Agent 独占 `Scripts/workspace.py`、`Tests/check_layout.py`、`*.Build.cs`、`.uproject`、依赖声明、共享 RPC 入口和测试注册。按实际完成的模块显式传 ON，校验单个聚合库。冻结下文的操作回执与版本约定 |
| G1 背包与装备布局 | 可先做布局测试，接入需 E1/A1、G0 | 库存负责人独占 Gameplay 的 `Inventory/` 与 Client 的 `Inventory/`。提供仅在副本上运行的物料、实例、换装、格位验证接口。原拆分、整理、丢弃、私人箱子和外观回归通过 |
| G2 随机与奖励记录 | 可与 G1 并行，接入需 G0/L1 | 服务端私有 `Rewards/` 和独立测试。锁定随机输入、记录抽取结果、按领取状态返回，第三方下载和模块依赖交 G0 登记。无权直接改背包 |
| G3 资源与工单 | G1、C1，资源点另需 R1 | `Harvest/`、`Crafting/`。先打通锯木厂与手工装配，后接公共伐木点。设施建造复用现有占地与支撑。不要另写挖矿、箱子或通用建筑系统 |
| G4 战斗与疾步 | G0、A1、B1R，技能需 S1，收费需 G5 的钱包接口 | `Abilities/`、`Combat/`。先用训练目标验证普攻和倒地，接入一个会攻击的测试怪。实现体力、冷却、疾步和安全落点恢复。与 G3 独立，角色类入口由 G0 合流 |
| G5 钱包与商店 | G1、M1 | `Economy/`。提供余额增减预演、固定价买卖、交单入账和学习扣款接口。G3 与 G4 只消费接口，不能各建钱包 |
| G6 委托与分配 | Q1、G2、G4 的击败事件、G5 | `Quests/` 以及独立联机用例。个人委托、组队参与筛选、待领奖、重复交单与满包重试。所有背包变更只走 G1 |

G0 在各批次集中合并 PlayerController、角色、HUD、模块清单和测试入口。其余开发者提交新组件与所需挂载点说明。避免多个 Agent 同时运行会写入相同 BuildArtifacts、安装目录或 UE 构建缓存的命令。共享规则和 GameTools 调用放在 `GalaxyHavenGameplay`，纯服务端裁决放在 `GalaxyHavenServer`，界面与预测放在 `GalaxyHavenClient`。Gameplay 不反向引用专属模块。

### G1 需要先解决的三处实际冲突

1. **材料索引与物品编号共用。** [GHMaterials.h](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Inventory/GHMaterials.h) 只有木材、泥土、石材、铁矿、铜矿。[GHBagSlots.h](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Inventory/GHBagSlots.h) 又要求 `Foundation == ResourceCount`。建议保留原物品编号，新增木板、砖、金属和勘探背包时通过显式双向映射与类型判定解耦。排查 `Item < Foundation`、`Item >= Helmet`、数组下标强转、外观和序列化。不要默认为铁矿就是精炼金属。首轮可由测试设施供应金属。
2. **当前已经穿着普通背包。** [GHBagSlots.cpp](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHBagSlots.cpp) 初始化时填满八个穿戴槽。勘探背包作为同一部位的另一件装备，具有独立实例和定义 ID。原 `Worn()` 的 8 位掩码只能表示有没有穿，无法表达款式。普通背包不加格，换下后也要有位置。确定实例唯一性，禁止整理时把同类独立装备合堆。
3. **格位不能直接把常量 30 改成 32。** 建议自由格与穿戴位采用独立逻辑地址 `{区域, 序号}`，在网络和界面边界映射。保留 8 个稳定穿戴位，自由格默认 30，穿勘探背包时 32。按卸旧、穿新之后的最终布局预演，包括换下物占格。缩容时优先把溢出格搬到低位空格，仍放不下则整笔拒绝。同步调整 [GHFieldPack.cpp](../GalaxyHaven/Source/GalaxyHavenClient/Private/Inventory/GHFieldPack.cpp)、[GHBagInput.cpp](../GalaxyHaven/Source/GalaxyHavenClient/Private/Inventory/GHBagInput.cpp)、拖放命中、排序、格位版本与测试。现有 `Reconcile` 对无空位有断言，新增物品前要提供可拒绝的预演路径。

### 跨模块提交顺序

1. 客户端只发意图、目标、数量、请求编号和预期版本。服务端按会话、操作者、操作类型、请求编号查回执。相同编号和相同内容返回原结果，即使当前版本已变。编号相同但内容不同拒绝。窗口外旧号拒绝，不能当成新操作。满包等失败后重试应使用新请求号，保留原工单或奖励 ID。
2. 复核归属、距离、资格、目标代次、配方或价表版本。库存既要核对 `Snapshot.Revision` 也要核对 `Layout.Version`，因为仅移动格位也可能使换装预览失效。旧请求、溢出的版本号、不可用目标均拒绝。
3. 在局部候选状态上调用规则。按索引将材料增量送入 `inventory::apply_batch`，再验格位、独立实例、钱包、进度和目标状态。现有 [ApplyMaterials](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHInventoryComponent.cpp) 会直接更新真实库存和版本，后续仍可能失败时不可提前调用。
4. 在服务端同一串行处理段复核受影响版本，统一替换候选状态，记录回执，再发通知。每份变化的状态只升一次版本，拒绝或无变化不升版。不可逆的奖励、扣款和击败事件有独立业务 ID，不能只靠 RPC 请求号去重。只向所属玩家下发私有钱包、背包、任务和奖励。
5. 工单按 `空闲 → 加工中 → 待领 → 已领` 变化。开工同笔扣料并登记，按有效在线加工时间推进。完成只写待领物，领料同笔入包并标已领。首版建议有未结工单的机器拒绝主动拆除，因坍塌被毁时服务端按原工单 ID 保留待处理记录，明确补领或退料其一，不能两者都给。测试方案采用加工中退原料、已完成补领成品。
6. 单次击败按 `遭遇 ID + 击败序号 + 角色 ID` 核对有效参与。只有同场且符合条件者各获一次进度与各自奖励，最后一击不独占。任务达标和交单分开，重复击败事件不叠加。公共采集点按点位代次串行竞争，只有成功入包的一方消耗资源。

### G2 与 G4 的实现选择

- **服务端随机**　用第 6 节的 Philox4x32-10。由游戏分配不重复的 u64 抽取 ID，并在原奖励记录中保存，与客户端请求号分离。建议 key 为服务端会话种子低、高 32 位，counter 四个字依次为抽取 ID 低位、高位、用途编号、尝试号。固定取结果第一个 u32。用途编号和算法版本随配置冻结。独立抽取使用新 ID，重发沿用已确定结果。仅用于玩法随机，不用于身份或安全令牌。
- **无偏区间**　要求 `1 ≤ W ≤ UINT32_MAX`。以 u64 计算 `limit = (2^32 / W 向下取整) × W`。若 `x < limit` 则返回 `x % W`，否则递增尝试号重取，尝试号溢出时拒绝而不回绕。W=1 必为 0。W=3 时注入 `0xffffffff` 再注入 5，预期拒绝首数，得到 2。抽取与领取分离，背包满时保留原条目、数量和表版本。
- **GAS 接入**　当前 [Gameplay.Build.cs](../GalaxyHaven/Source/GalaxyHavenGameplay/GalaxyHavenGameplay.Build.cs) 未声明 GameplayAbilities。G0 核对工程插件和 GameplayAbilities、GameplayTags、GameplayTasks 依赖，按公开头实际需要选 Public 或 Private。G4 在服务端通过 Ability System Component 管理技能，AttributeSet 持有实时生命与体力，Gameplay Effect 管理临时效果。攻击在权威命中后调用 B1R，仅施加一次实际扣减。学习时先校验可授予与余额，再一次提交。施放时用 S1 做资格检查，最终成本与冷却只由 GAS 提交一次。验证重生重新绑定、重复授予、被拒预测与远端表现。

<a id="oss"></a>
## 6. 第三方选型与实测

**首选组合**　GameTools 私有使用 SafeInt 的受检整数运算。GalaxyHaven 服务端使用 Random123 的 Philox，地表沿用 FastNoiseLite，角色技能和临时效果使用 UE 自带 GAS。SML 保留为可编译备选。九项业务规则仍按本项目定义，避免引入第二份库存、生命、冷却或任务权威状态。

筛选顺序为实际玩法匹配、C++20 与双平台构建、能否隔离在私有实现、确定性、许可证与随包声明、上游发行和测试证据。下表标注“试编译”的三个项目有本机执行证据，其余基于上游说明、源码或已有工程接入。许可证列用于选型，正式引入时核对锁定提交及所用文件。引擎能力与开源库分列。

### 6.1 通过本机试编译的项目

| 候选与依据 | 可直接复用的部分 | 本期决定 |
| --- | --- | --- |
| [SafeInt](https://github.com/dcleblanc/SafeInt/releases) · 3.0.28a · MIT · [实现](https://github.com/dcleblanc/SafeInt/blob/eeb5103d86f22422f61d96d7fccde2944f54b430/SafeInt.hpp) | 单头文件的 `SafeAdd`、`SafeSubtract`、`SafeMultiply`、`SafeCast` 返回 bool，适合 i64 中间结果和窄化检查 | **F0 引入**。只在需要的实现文件使用。检查失败丢弃局部结果。禁用可能抛异常或终止进程的运算符路径 |
| [Random123](https://github.com/DEShawResearch/random123/releases/tag/v1.14.0) · v1.14.0 · [BSD 三条款](https://github.com/DEShawResearch/random123/blob/v1.14.0/LICENSE) · [官方向量](https://github.com/DEShawResearch/random123/blob/v1.14.0/tests/kat_vectors) | 给定 counter 和 key 可独立定位一次抽取，无需维护受线程顺序影响的全局随机流 | **G2 引入**。固定 `r123::Philox4x32_R<10>`，只在服务端私有代码使用。L1 仍只接收整数 |
| [Boost.Ext SML](https://github.com/boost-ext/sml/releases/tag/v1.2.0) · v1.2.0 · [BSL-1.0](https://github.com/boost-ext/sml) | 单头可表达编译期转换表，已试跑接单、达标、交单和重复拒绝 | **Q1 暂不依赖**。四个状态显式转换更方便从快照单步计算。出现多个正交或嵌套状态后，再比较模板编译时间与维护成本 |

**可复现输入**　试验代码放在本地被忽略的 `build/p01-research/`，不作为构建依赖。下表为实测下载文件的 SHA-256。上游自动生成的压缩包字节可能变化，校验失败需复核源码与提交，不自动更新散列。

| 文件 | 来源与版本 | SHA-256 |
| --- | --- | --- |
| `SafeInt.hpp` | [eeb5103d86f22422f61d96d7fccde2944f54b430](https://raw.githubusercontent.com/dcleblanc/SafeInt/eeb5103d86f22422f61d96d7fccde2944f54b430/SafeInt.hpp) | `932A5D6C247DE3B68865F84B31D7B80DEB8AE83D08162D4AA0595ED8918FD250` |
| `SafeInt.LICENSE` | [同一提交的 LICENSE](https://raw.githubusercontent.com/dcleblanc/SafeInt/eeb5103d86f22422f61d96d7fccde2944f54b430/LICENSE) | `A46919CC8F01EB73F6E4B84AF0D41B46B2A33B87C74E864279EF585079F82DA4` |
| `random123.zip` | [v1.14.0 标签 ZIP](https://codeload.github.com/DEShawResearch/random123/zip/refs/tags/v1.14.0) 对应 [726a093cd9a73f3ec3c8d7a70ff10ed8efec8d13](https://github.com/DEShawResearch/random123/commit/726a093cd9a73f3ec3c8d7a70ff10ed8efec8d13) | `65583398D24067BF8C3D9541D625866540CC94A6CF1A4C8EF8FE31B7CF0E04A4` |
| `sml.hpp` | [2d8485da6661519a7697b5f800c7165c543fa499](https://raw.githubusercontent.com/boost-ext/sml/2d8485da6661519a7697b5f800c7165c543fa499/include/boost/sml.hpp) | `F67D3BF7A4681C93A88F7A04DB55B42A99CE45C4687B2F40C0F2D99ECB16C849` |

**实测结果**　Win64 x64、VS 2022、v143 工具集 14.44.35207、MSVC 19.44.35223、CMake 3.31.8、Release、C++20，CTest **4/4 通过**。

- `normal` 和 `noeh` 链接现有安装包 `GameTools::GameTools`。测试 SafeInt 常规与越界加减乘、窄化，Philox 全零计数器与全零 key 得到 `6627e8d5 e169c58d bc57ac4c 9b00dbd8`，以及 `apply_batch` 成功后再次扣料拒绝并保持库存。
- `quest_normal` 和 `quest_noeh` 独立用 SML 验证四态转换、提前领奖、重复达标与重复交单。没有连接真实奖励系统。
- 普通配置 `/EHsc`，另一配置 `/GR- /EHs-c-`、`_HAS_EXCEPTIONS=0`，SafeInt 另设 `SAFE_INT_HAS_EXCEPTIONS=0`。首次外部消费未传 `/utf-8`，MSVC 读取含中文注释的已安装头时编译失败。补上与仓库一致的选项后通过。未测试 Linux Clang/libc++、UE 编译、跨平台回放或生产负载。
- 本机临时目录保留期间，可在根目录运行 `ctest --test-dir build/p01-research/probe -C Release -V --no-tests=error`。新检出不依赖该目录。正式合入时在本仓库单测重建 SafeInt 边界，在游戏测试重建 Philox 向量，避免测试只存在于临时目录。

### 6.2 按玩法对比其他开源方案

| 方向 | 项目与证据 | 兼容性判断及取舍 |
| --- | --- | --- |
| 合成、采集 | [Luanti 配方实现](https://github.com/luanti-org/luanti/blob/master/src/craftdef.cpp) 与 [节点掉落](https://github.com/luanti-org/luanti/blob/master/builtin/game/item.lua) · 配方文件 LGPL-2.1-or-later | 借鉴无序配方、节点和掉落分离的测试场景。源码依赖物品定义、引擎与脚本环境，不复制进静态库 |
| 合成、容器 | [Expressobits Inventory System](https://github.com/expressobits/inventory-system) · MIT · [版本记录](https://github.com/expressobits/inventory-system/releases) | 有 C++ 插件、制作与联机示例，依赖 Godot 节点与资源。可供未来 Godot 适配参考，当前只借鉴工单和容器边界 |
| 装备、库存 | [Inventory Plugin Community](https://github.com/DanieltheDeveloper/inventory-plugin-community-version) · MIT | UE 5.5 系列的槽位、数据资产和网络组件接近需求，但会与现有库存 RPC、所有者复制及布局重叠。未验证 UE 5.9，不替换现有系统 |
| 装备、格位 | [GLoot](https://github.com/peter-kish/gloot) · MIT | Godot 库。可参考物品约束和装备槽，不能直接供独立 C++20 目标使用 |
| 属性、战斗、技能 | [Mythic](https://github.com/JamesMillsDev/mythic) · MIT | 覆盖属性、修正、伤害、技能和背包。范围与既有库存、拟用 GAS 大量重叠。未证实可独立导出符合本项目约束的数值内核，不引入整套框架 |
| 技能与联机 | [GASDocumentation](https://github.com/tranek/GASDocumentation) · MIT | 作为多人 GAS 示例参考。版本行为以本机引擎和官方文档为准，不整包复制示例工程 |
| 资源分布 | [FastNoiseLite](https://github.com/Auburn/FastNoiseLite) · MIT · [现有声明](../GalaxyHaven/ThirdPartyNotices.txt) | **沿用游戏已有 1.1.1**。继续生成地形噪声与矿脉。有限资源点的库存和刷新由 R1 计算，无需二次接入噪声库 |
| 任务数据 | [SUQS](https://github.com/sinbad/SUQS) · MIT · [联机指南](https://github.com/sinbad/SUQS/blob/master/docs/Multiplayer.md) | 有数据表、服务端进度和复制视图。可借鉴策划录入方式。现阶段需逐角色进度、同场共享与单次结算，不并行维护第二份任务状态 |
| 任务状态 | [HFSM2](https://github.com/andrew-gresyk/HFSM2) · MIT · [2.12.1 发行记录](https://github.com/andrew-gresyk/HFSM2/releases) | C++ 单头，适合层次状态机。与 SML 同属后续复杂任务候选，当前无层次状态需求 |
| 任务插件 | [UE5_QuestSystem](https://github.com/Nyntex/UE5_QuestSystem) · GPL-3.0 | 上游注明没有实现复制。当前需要服务端裁决，且不计划引入此许可的代码，只参考目标拆分 |
| 交易算术 | [Boost.SafeNumerics](https://github.com/boostorg/safe_numerics) · [异常策略](https://www.boost.org/doc/libs/latest/libs/safe_numerics/doc/html/exception_policies.html) | 可定制检查策略。需要对接类型和错误策略，现有固定宽度入参与显式状态码更适合 SafeInt 布尔函数 |
| 交易金额 | [decimal_for_cpp](https://github.com/vpiotr/decimal_for_cpp) · 上游标注 BSD | 提供定点和多种舍入策略。首版单货币、最小单位和整单向下取整已足够，等出现多精度币种再复核 |
| 随机流 | [pcg-cpp](https://github.com/imneme/pcg-cpp) · [Apache-2.0 或 MIT](https://github.com/imneme/pcg-cpp/blob/master/include/pcg_random.hpp) | 适合顺序随机流。按事件独立回放时需约定流及推进位置，G2 优先使用可按计数器直接定位的 Philox |
| 权重抽样 | [walker_vose](https://github.com/hfgong/walker_vose) · MIT | 预处理后常数时间抽样适合大静态表。首版需要整数票号可穷举且表很小。若实测热点集中在重复抽取，再比较预处理成本、内存和边界一致性 |
| 多选掉落 | [reservoir-sampler](https://github.com/gameraccoon/reservoir-sampler) · MIT | C++17 加权蓄水池抽样适合流式选 K 项。当前固定表有放回单抽，语义不同 |
| 掉落表 | [TrinityCore LootMgr](https://github.com/TrinityCore/TrinityCore/blob/master/src/server/game/Loot/LootMgr.cpp) · 文件 GPL-2.0-or-later | 借鉴按来源区分掉落模板、分组和资格的测试思路。依赖 MMO 服务端对象与数据表，不复制源码 |

**引擎能力**　[Epic 的 GAS 说明](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-ability-system-for-unreal-engine) 和 [Gameplay Effects](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-effects-for-the-gameplay-ability-system-in-unreal-engine) 支持角色属性、能力及效果生命周期。GAS 属于现有 Unreal 依赖，单独在游戏侧启用，不计入第三方开源库。

### 6.3 正式接入检查

- F0 把锁定的 SafeInt 头与许可证一并放在 `third_party/safeint/`，记录原始来源与散列，保留原字节。正式构建不联网。只为使用它的 `GameTools<组件>Objects` 设置 `SYSTEM PRIVATE` 包含路径，且先检查目标存在。按需私有设置宏，禁止修改调用方全局编译选项。测试和示例从公开 API 验证结果。
- [构建回归](tests/build_regression.cmake) 有显式复制目录清单，加入 `third_party`。安装包保留第三方许可说明，例如 `share/GameTools/licenses/`，不把第三方头暴露给消费者。检查 [安装清单](cmake/PruneModules.cmake) 的清理范围，避免误删用户文件。
- G0/G2 在游戏侧按已有 FastNoiseLite 的校验方式准备 Random123，固定校验输入，保留 LICENSE 和所用头的版权信息，更新 `ThirdPartyNotices.txt` 和随包声明。仅服务端模块私有包含，保证编辑器的专用服模式也可用。GameTools 默认构建与客户端目标不得因此下载 Random123。
- 任何候选升级先核对许可证、发行差异和散列，再重跑两平台测试、官方向量与游戏回放。若随机结果改变，保留既有奖励结果并切换算法版本。未通过时回退依赖版本，不能更换算法后沿用旧版本号。

<a id="verify"></a>
## 7. 合流与验收清单

### 7.1 主 Agent 合流

1. 每个模块在 [Modules.cmake](cmake/Modules.cmake) 末尾按第 1 节组件名追加，沿用默认 ON 和 `GAMETOOLS_BUILD_<全大写组件名>` 开关。在根 [CMakeLists.txt](CMakeLists.txt) 调用 `gametools_module(Crafting modules/crafting/src/recipe.cpp)` 等，保留对象文件复用、单模块库、单一聚合库和头文件安装。不得要求链接者另找第三方包。
2. 依 [现有测试结构](tests/CMakeLists.txt)，按目标存在条件注册 `<目录>.<主名>` 单库测试和 `aggregate.<目录>_<主名>` 聚合示例。同步注册 [安装包示例](examples/CMakeLists.txt)。组合示例只在全部依赖存在时构建。更新 [构建回归](tests/build_regression.cmake) 关闭列表，优先从模块清单读取，避免只覆盖旧五项。
3. 共享工作树中的单卡可先在 `build/agent-<编号>/` 放临时 CMakeLists，以 C++20 直接编译自己的一份源文件与单测，给自己的目标加模块 include 和必要的私有头路径，MSVC 加 `/utf-8`。单卡结果不能代替主 Agent 的正式安装测试。
4. 更新根 README 的状态、模块列表、开关、安装路径与单模块示例。原“仅背包”等命令只关了旧模块，新增默认 ON 模块后要同步关闭其余项。同步更新示例 README，不改历史资料。建议 [独立验证工程](tests/verification/README.md) 增加可复现对照与热路径计时。
5. **I0** 在 `examples/` 组合 C1 + Inventory + E1，验证开工、满包、领取、制作和换装的候选状态。另组合 A1 + B1R，验证同一套装备加成只算一次，卸装后伤害恢复。**I1** 组合 R1 + L1 + Q1 + M1 + S1 + Inventory，复现下表。示例使用本地测试数据与副本，真实配方、定价、计时和网络逻辑仍归游戏。

### 7.2 构建命令

GameTools 根目录执行。任一步失败即停止该条验收，保留首个错误。以下为 Windows PowerShell，Linux 把安装路径的 `Win64` 换成 `Linux`，配置时保留 Release。配置、构建、CTest、安装均由 [build.cmake](build.cmake) 顺序执行。

```powershell
cmake -P build.cmake
cmake -S examples -B build/p01-consumer -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/Release/lib/cmake/GameTools"
cmake --build build/p01-consumer --config Release --parallel
ctest --test-dir build/p01-consumer -C Release --output-on-failure --no-tests=error
cmake -P tests/build_regression.cmake
```

**单模块矩阵**　下例用于 Win64，九项全部合入后依次验证新旧 14 个模块。P0 合流时从列表中删去尚未注册的五个 P1 名称。核对实际安装目录和目标，不能只看测试总数。Linux 对应的归档名为 `libGameTools<组件>.a` 和 `libGameTools.a`。

```powershell
$all = 'Inventory','Math','Destruction','Building','Voxel','Crafting','Attributes','Equipment','Combat','Resource','Skill','Quest','Economy','Loot'
foreach ($keep in $all) {
    $flags = foreach ($name in $all) {
        if ($name -ne $keep) { "-DGAMETOOLS_BUILD_$($name.ToUpperInvariant())=OFF" }
    }
    cmake @flags -P build.cmake
    if ($LASTEXITCODE) { throw "$keep 构建失败" }
    $folder = $keep.ToLowerInvariant()
    $prefix = "$PWD/out/Win64/$folder-only/Release"
    if (!(Test-Path -LiteralPath "$prefix/lib/GameTools$keep.lib")) { throw "$keep 缺少模块库" }
    if (!(Test-Path -LiteralPath "$prefix/lib/GameTools.lib")) { throw "$keep 缺少聚合库" }
    if (!(Test-Path -LiteralPath "$prefix/include/gametools/$folder")) { throw "$keep 缺少头文件" }
    foreach ($other in $all) {
        if ($other -eq $keep) { continue }
        $otherFolder = $other.ToLowerInvariant()
        if ((Test-Path -LiteralPath "$prefix/lib/GameTools$other.lib") -or
            (Test-Path -LiteralPath "$prefix/include/gametools/$otherFolder")) { throw "$keep 残留 $other" }
    }
    $consumer = "build/p01-consumer-$folder"
    cmake -S examples -B $consumer -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$prefix/lib/cmake/GameTools"
    if ($LASTEXITCODE) { throw "$keep 消费者配置失败" }
    cmake --build $consumer --config Release --parallel
    if ($LASTEXITCODE) { throw "$keep 消费者编译失败" }
    ctest --test-dir $consumer -C Release --output-on-failure --no-tests=error
    if ($LASTEXITCODE) { throw "$keep 消费者测试失败" }
}
```

补测单独关闭每项、同目录重装、禁用组件用 `find_package(GameTools CONFIG REQUIRED COMPONENTS …)` 应失败、原五模块组合、Debug 和 Linux。安装后从无源码包含路径的外部程序链接，确认没有 .gitkeep、第三方头或禁用模块残留。高频对照建议按 0/8/64 个属性项、1/16/128 个配方行、1/16/256 个权重项与连续命中计时。Release 预热后重复 5 轮，记录输入、调用次数、中位耗时、机器、编译器和校验和，避免优化掉循环。计时不作为跨机器固定门槛。

游戏仓库根目录执行下列命令。先在本地工作树验证，再按项目发布流程先发布 GameTools、后更新游戏依赖锁并验证 `--locked`。仅在获得相应发布授权后执行发布操作。

```powershell
python Tests/check_layout.py
python Scripts/workspace.py build tools
python Scripts/workspace.py build editor
python Scripts/workspace.py build client
python Scripts/workspace.py build server
python Scripts/workspace.py run multiplayer --seed 2026
```

### 7.3 用同一份账目验收

使用独立测试数据，起始钱包与下列材料均为零，预先提供可用测试设施。普通服初始会发木材，须隔离这份测试数据或只核对增量。表中余额和数量为该步完成后的值。

| 步骤 | 星币 | 木材 | 金属 | 砖 | 木板 | 额外断言 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 采集，完成一次有效击败 | 0 | 8 | 3 | 0 | 0 | 双人各自达标，未交单不发钱。额外掉落用独立测试表，不计入此账 |
| 在大厅交首单 | 100 | 8 | 3 | 0 | 0 | 每人只能领一次 |
| 卖出 2 份金属，每份 10 | 120 | 8 | 1 | 0 | 0 | 手续费为零 |
| 买 1 块砖 | 110 | 8 | 1 | 1 | 0 | 失败时钱物不变 |
| 学习疾步 | 100 | 8 | 1 | 1 | 0 | 再次学习不收费 |
| 模拟支付购星款 | 0 | 8 | 1 | 1 | 0 | 仅做扣款样例，未实现星球交易 |
| 模拟建仓库、锯木厂 | 0 | 2 | 1 | 0 | 0 | 分别消耗 2 木 1 砖、4 木 |
| 开工，完工待领 | 0 | 0 | 1 | 0 | 0 | 机器中有且只有 1 块木板 |
| 领取 | 0 | 0 | 1 | 0 | 1 | 再领不得增加 |
| 制作并穿戴勘探背包 | 0 | 0 | 0 | 0 | 0 | 只生成一件，自由格 30 → 32，旧装备有去处 |

### 7.4 联机验收与交接

每项用新空服。两端分别执行 `Automation RunTests GalaxyHaven.Network.<用例>`。记录请求 ID、状态版本、角色、目标及最终差量，日志中不输出服务端种子或私有密钥。

| 用例 | 必须观察到的结果 |
| --- | --- |
| `CraftAndWear` | 开工后重复确认不再扣料。满包领取失败，腾位后只得一份。满 32 格卸包失败，减到有足够位置后成功。穿戴位与道具不串位 |
| `HarvestRace` | 两人抢最后一份木材，只增加一人的背包。旧代次请求不能采走刷新后的新资源，旁观端能看到耗尽和刷新 |
| `FightAndLoot` | 同场有效参与者各获一次进度，旁观者不得进度。过量伤害只触发一次倒地。奖励满包可重领同一结果，先后顺序不改变个人掉落 |
| `QuestTradeSkill` | 重复交单和重复学技能都只结算一次。满包、余额不足、过期报价、冷却中释放均不多扣资源。客户端预测被拒后恢复 |
| `TransactionReplay` | 丢回执后重发原请求返回同一结果。同号换参数拒绝，换号重复领取也拒绝。核对库存、格位、钱包、工单各自版本及远端可见范围 |

回归现有 `GalaxyHaven.Network.PackActions`、`Terrain`、`FieldPack`、`BlockBridge` 和 `BlockRepair`，按游戏 README 各自的普通服、满材料服或专用参数执行。分开报告 **库单测通过、安装包通过、游戏构建通过、一服双端通过、尚未验证**。本期无法据此宣称断线重登或跨进程存档已完成。

<a id="delivery"></a>
## 8. 实施与验证记录

### 8.1 规则库

九个组件都可独立构建和链接。各模块目录的 README 记录了输入、返回值和拒绝顺序。各自的 `tests/` 覆盖边界及拒绝后的状态，`examples/` 只经公开 API 调用。F0 按[锁定版本](third_party/safeint/README.md)引入 SafeInt，私有头和引擎类型均未进入公开 API。

| 卡 | 实现入口 | 可复查的断言 |
| --- | --- | --- |
| C1 | [合成](modules/crafting/src/recipe.cpp) | 重复行先合并，缺料返回整张诊断表，非法输入不覆盖结果 |
| A1 | [属性](modules/attributes/src/value.cpp) | 负倍率归零，整数溢出拒绝，反复穿脱从基础值重算 |
| E1 | [装备](modules/equipment/src/loadout.cpp) | 跨槽冲突一次列出，缓冲区不足不写入 |
| B1R | [战斗](modules/combat/src/damage.cpp) | 暴击和减免逐步取整，零生命不重复倒地 |
| R1 | [采集](modules/resource/src/harvest.cpp) | 容量不足不消耗余量，刷新临界毫秒只恢复一次 |
| S1 | [技能](modules/skill/src/eligibility.cpp) | 重复学习、体力差一和冷却未结束均不扣款 |
| Q1 | [委托](modules/quest/src/progress.cpp) | 计数饱和，交单失败可以保留原待领状态 |
| M1 | [交易](modules/economy/src/trade.cpp) | 整单取费，卖方入账溢出或买方余额不足不结算 |
| L1 | [掉落](modules/loot/src/draw.cpp) | 穷举票号，尾部溢出时首项命中也无效 |
| I0 | [加工与换装](examples/workshop.cpp) · [装备与受击](examples/equipped_hit.cpp) | 满包领取与卸装失败保持原状，攻击加成只计算一次 |
| I1 | [首次出航账目](examples/first_journey.cpp) | 从零余额到交单、交易、学习、扣款及制作。购星与仓库只用账目模拟 |

### 8.2 游戏接入

| 卡 | 入口 | 运行边界 |
| --- | --- | --- |
| G0 | [工具脚本](../GalaxyHaven/Scripts/workspace.py) · [请求与回执](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) | 个人日志仅复制给本人。会话最近 32 条请求可重放，同号改参和窗口外旧号拒绝 |
| G1 | [格位](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHBagSlots.cpp) · [库存](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Inventory/GHInventoryComponent.cpp) | 保留 30–37 穿戴地址，38–39 为扩容格。装备、物料和布局按最终状态统一验证 |
| G2 | [Philox](../GalaxyHaven/Source/GalaxyHavenServer/Private/Rewards/GHRewardDraw.cpp) | 单营地训练兽按遭遇代次与玩家 ID 生成抽取 ID，领取重试沿用原先抽中的金属数量 |
| G3、G5、G6 | [规则组合](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourneyPlans.cpp) · [专用服裁决](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) | 在同一提交入口校验工单、采集、钱包和委托。营地提供公共试用设施，也能在已有地基上建个人锯木厂 |
| G4 | [疾步](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Abilities/GHAbilities.cpp) · [训练兽](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHTrainingBeast.cpp) | GAS 管理体力与冷却。服务端批准后再施放疾步，由角色移动组件处理校正。客户端未提前扣费或预测技能位移，无额外预测撤销路径 |
| 操作与复测 | [营地面板](../GalaxyHaven/Source/GalaxyHavenClient/Private/Journey/GHCampPanel.cpp) · [联机自动化](../GalaxyHaven/Tests/verify_journey.py) | 落地后 J 打开，K 普攻，L 疾步。公开协作按同一营地、实际命中和击败时仍在场判定，委托进度要求已接单 |

### 8.3 验证范围

Win64 MSVC 及 WSL Ubuntu 24.04 GCC 13.3 均已通过 Release 和 Debug 各 39 项 CTest，Release 安装包示例 21 项、独立对照与计时 14 项。两边都跑通了 14 个组件各自独立安装与消费，以及构建缓存、快速浮点和重装回归。Win64 还逐项验证了禁用组件不能被 `find_package` 要求启用。热路径数值见[计时记录](tests/verification/README.md)，仅代表本机 CPU 的纯规则调用。重复验证按第 7.2 节执行。

游戏联机测试使用种子 2026，每项新开一个编辑器专用服和两个独立图形客户端。可在 GalaxyHaven 根目录用 `python Tests/verify_journey.py` 复跑。日志按场景分开保存在 `Saved/Logs/P01-*/`，日志、缓存与本机构建产物不进版本库。

| 验收层次 | 本机结果 | 日志位置 |
| --- | --- | --- |
| 工程与安装产物 | `Tests/check_layout.py` 12/12，游戏侧 GameTools 消费测试 4/4，Win64 Editor 编译链接成功 | GalaxyHaven 的 `Saved/Logs/p01-editor12.log` |
| Win64 独立目标 | Development Server 和 Client 都完成编译及链接，产物为 `Binaries/Win64/GalaxyHavenServer.exe` 与 `GalaxyHavenClient.exe`。三份目标清单都登记了 `ThirdPartyNotices.txt` | `Saved/Logs/p01-server13.log`、`Saved/Logs/p01-client14.log` |
| 专用服 | 5/5，覆盖布局、勘探装备、Philox、GAS 战斗与工单失去支撑 | `Saved/Logs/p01-net6.log` 中的 Server |
| 新增联机 | 6/6，每项两端成功。通过第 7.4 节五项并加测 Mill。疾步检查双方实际位移、私有体力与冷却拒绝。重放检查同号改参、旧价表和超过 32 条后的重发 | `Saved/Logs/p01-net6.log` |
| 原有联机 | 5/5，每项两端成功。含 PackActions、Terrain、FieldPack、BlockBridge、BlockRepair | `Saved/Logs/p01-net2.log` 前五项 |
| 规则库 | 两平台配置与安装矩阵见上，Linux 运行在 WSL 的独立源码副本 | GameTools 的 `build/p01-final-*.log`、`build/p01-regression.log`、`build/p01-linux.log` |

本机独立目标构建时，因内存竞争在工作区脚本调用的 UE 构建命令上附加 `-MaxParallelActions=8` 和 `-UBASharedMemoryTempFile=<独立临时路径>`。未修改全局构建配置。Linux 仅验证独立规则库，未用 UE 的 Linux SDK 构建游戏。联机验证使用编辑器进程，未验证打包发行版。

本次按两个本地工作树联调，未提交或推送，也未变更游戏依赖锁。发版前先发布 GameTools，再更新 GalaxyHaven 依赖并执行 `--locked`。当前未做跨进程持久化、重连恢复、跨星球旅行、玩家市场或离线生产。
