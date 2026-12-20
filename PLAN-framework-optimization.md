# GameTools 与 GalaxyHaven 框架优化 · 多 Agent 临时任务书

**状态　B1–B8 已迁移到 CSV 与 UE 原生 DataTable，B9 参数统一已通过 Editor 快速验收，C3 独立 Server 构建暂停**　2026-12-20 更新。旧卡片保留原实施路径，业务配置以 [B8](#csv)、[B9](#b9) 和[签收记录](#handoff)为准。

[直接派工](#dispatch) · [基线](#baseline) · [分工与合并](#ownership) · [A 业务拆分](#services) · [B 配置驱动](#content) · [B8 配置标准化](#csv) · [B9 参数统一](#b9) · [B10 配置完善](#b10) · [C 依赖锁](#lock) · [验收](#verify) · [交付](#handoff)

| 要解决的问题 | 第一阶段完成时能观察到什么 | 主要改动位置 |
|---|---|---|
| A　业务集中在少数入口 | 近战期间工单完工，合法松键仍出招。交易、生产、战斗各自校验所需状态，新业务无需继续扩写 `Decide` | GalaxyHavenServer、Gameplay |
| B　新增内容需要反复写代码 | 只增加一条商品和一条配方配置，重启测试服后两端可见，专服按新定义结算，原有内容行为不变 | GalaxyHavenGameplay、Client、Config |
| C　依赖版本落后 | 从声明的远端取得锁定提交，干净副本能构建库和 UE 目标。缺少接口时，工具构建阶段给出具体文件和版本 | GalaxyHaven 的依赖文件、脚本与测试，GameTools 发布 |

**范围选择**　A 覆盖现有 Journey 全部操作。B 先交付商品与配方两条可玩的完整流程，再按 B4–B7 扩到装备、技能、任务等内容。C 先查版本并补验证，满足发布条件后再落锁。保留目前的 UE 模块方向、独立 C++20 库及专服联机方式。本轮不引入数据库、通用事件总线、独立配置引擎或新插件。

<a id="dispatch"></a>
## 1. 可直接发给主 Agent 的指令

> 执行 GameTools 根目录 `PLAN-framework-optimization.md`。你是主 Agent，先完成 M0，报告两个仓库当前提交、已有改动、基线结果和与本文的差异。明确共享接口和写入归属后，并行分派 A、B、C 三个子 Agent。第一阶段覆盖 A1–A4、B1–B3、C1–C3 和 M1–M3。按第 3 节分批汇合，由你独占请求协议、共享入口接线、联机脚本注册和最终构建。每卡先补能判断成败的测试，再实现，再交回文件清单、结果和未验项。已有正确实现直接复测，保护本机其他改动。未经用户授权不提交、不推送、不改变远端。候选提交尚未发布时继续完成 A、B 和 C 的本地验证，把正式落锁标为待发布。按第 7 节执行一服双端验收，按第 8 节交付。第一阶段通过后，再按用户指定的 B4–B7 批次继续。

**单独执行时可复制下面任意一条。** 只做一条线时，主 Agent 仍负责该线必需的共享改动和验收。

- **A 业务拆分**　“先执行 M0，再完成 A1–A4。保持现有内容和协议用法，先验证旧行为，拆分服务端处理和版本检查。重点复测工单完成与松键交错、重复领取、近战取消、库存失败不变。B 未合入时沿用旧报价与配方函数。”
- **B 配置驱动**　“执行 B1–B3，迁移现有四种交易和两种配方。主 Agent 负责 M1、M2 的协议及服务端接入。用只改配置的新增商品和新增配方证明开发流程。A 未合入时由现有业务入口调用新规则，保留现有提交路径。”
- **C 依赖修复**　“执行 C1–C3。核实远端可获取的候选提交，补充安装包消费和缺失头文件检查。只在发布条件成立后更新锁，并验证干净环境的 `--locked` 构建。保留普通开发模式，不动已有工作树。”
- **扩展配置**　“基于已验收的 B1–B3，执行第 5 节指定的 B4、B5、B6 或 B7。先列出现有定义、消费点和联机用例，逐项迁移。用新增同类内容无需新增业务分支作为验收条件。”
- **B8 配置标准化**　“按第 5 节 B8 分表迁移业务配置，保留 F10 和网络权限。M 负责批量导入、核对生成资产与一服双端验收。日常新增同类内容按[CSV 操作说明](../GalaxyHaven/README.md#csv-配置与-datatable-导入)执行。”
- **B9 统一参数**　“按第 5 节 B9 并行核对业务表、UE 设置、F10 界面及保存。M 集成统一读取和校验，验证旧 INI 冲突、重置、重启与晚加入，只增量编译 Editor。”

<a id="baseline"></a>
## 2. M0 开工前复核

### 2.1 已核实的事实

| 位置 | 编制时看到的事实 | 实施时的处理 |
|---|---|---|
| [服务端入口](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) | `Decide` 同时处理营地、战斗、骑乘、采集、生产、任务、装备、交易。统一版本检查位于疾步和近战分支之前，末尾 `default` 进入交易 | 先枚举当前操作和拒绝顺序，未知操作显式拒绝 |
| [共享请求与回执](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) | `Send` 填写多种版本并复用 `Sent`。`ServerAct` 保存最近 32 条回执。工单完成会递增 `Journal.Revision` | 工单与松键交错是源码推断的风险，尚无本轮联机复现。用 A1 固定交错顺序 |
| [共享规则](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourneyPlans.cpp) 与 [营地面板](../GalaxyHaven/Source/GalaxyHavenClient/Private/Journey/GHCampPanel.cpp) | `Price` 逐项判定商品，`Recipe(bool)` 在两种配方间选择，面板固定列出按钮。已有 F10 调参和按工单保存的数量 | 定义、展示、预览、专服计算和测试一起迁移 |
| [依赖锁](../GalaxyHaven/dependencies.yaml) 与 [构建脚本](../GalaxyHaven/Scripts/workspace.py) | 对照 GameTools `2f5225e`、GalaxyHaven `ae5d9ec`。游戏正式代码使用 15 个模块的 28 个头文件，锁定的 `f1b69f8` 缺 12 个。已复现本机 `build tools --locked` 因版本不同而拒绝 | 文件缺口和锁定检查失败分别取证。未将旧版本完整 UE 编译当成已跑过的测试 |

### 2.2 开工记录与边界

1. 先读两库的 [GameTools 约定](AGENTS.md)、[首页](README.md)、[GalaxyHaven 约定](../GalaxyHaven/AGENTS.md)、[首页](../GalaxyHaven/README.md)和目标模块说明。复核 [合成](modules/crafting/README.md)、[经济](modules/economy/README.md)、[背包](modules/inventory/README.md)、[动作](modules/action/README.md)的状态归属。
2. 从 GameTools 根目录运行下列只读命令。记录两端完整 SHA、已有变更和各任务将接触的文件。编制时游戏侧 `Scripts/workspace.py`、`Tests/check_layout.py`、`Tests/verify_journey.py`、调试代码等已有改动。若实施时仍在变化，先读差异，仅合并本任务所需片段。禁止重置、清空、暂存他人工作或覆盖整个文件。
3. 跑第 7 节现有检查，至少保留 `TransactionReplay`、`CraftAndWear`、`MeleeInput` 的改动前结果。区分已存在的失败与本次引入的回归。缺工具时记录实际阻塞，继续其他可独立工作。
4. 主 Agent 给子 Agent 同一份操作清单、接口草案和归属表。核实当前 `EGHAction`、`FGHJourneyRequest`、`FGHReceipt`、`FGHJournal`、`PriceVersion`、材料索引、配置来源、调试键和联机脚本支持的用例名。若代码已变化，在开工记录中修正对应卡片。

```powershell
git status --short --branch
git rev-parse HEAD
git -C ../GalaxyHaven status --short --branch
git -C ../GalaxyHaven rev-parse HEAD
Get-Content ../GalaxyHaven/dependencies.yaml
git diff --stat
git -C ../GalaxyHaven diff --stat
```

<a id="ownership"></a>
## 3. 多 Agent 分工与合并顺序

下表路径以 GalaxyHaven 为根。`Gameplay`、`Server`、`Client` 分别表示 `Source/GalaxyHavenGameplay`、`Source/GalaxyHavenServer`、`Source/GalaxyHavenClient`。同一时刻每个文件只有一个写入者。未列出的共享文件由主 Agent 分配后再写。

| 写入者 | 独占文件与责任 | 交给主 Agent 的内容 |
|---|---|---|
| 主 Agent M | `Gameplay/Public/Journey/GHJourney.h`、`Gameplay/Private/Journey/GHJourney.cpp`、`Server/Private/Journey/GHJourneyService.*`、`Server/Private/GalaxyHavenServerModule.cpp`、`Tests/verify_journey.py`、现有跨域联机测试、根 README、UE 构建目标 | 协议、路由、候选状态提交、各组集成、测试注册和最终验收 |
| 子 Agent A | `Server/Private/Journey/` 下新建的领域处理文件及私有上下文，`Server/Private/Tests/` 新增业务测试，`Client/Private/Tests/` 新增 `JourneyIsolation` 联机测试 | 每个操作的处理函数、版本依赖、旧分支移除范围、测试名和预期日志 |
| 子 Agent B | `Gameplay/{Public,Private}/Journey/GHJourneyPlans.*`、新定义与校验文件、`Config/DefaultGame.ini` 对应段、`Client/Private/Journey/GHCampPanel.cpp`、新增配置测试和 `Catalog` 联机测试 | 目录查询、解析与试算接口，默认配置、独立测试配置、界面入口、调试参数映射 |
| 子 Agent C | `Scripts/workspace.py` 的依赖检查、`Tests/check_layout.py`、`Tests/CMakeLists.txt`、新增安装包消费测试。`dependencies.yaml` 仅在 M 确认 C2 后由 C 写 | 远端证据、缺失接口清单、候选 SHA、锁变更、正反例和复现命令 |

**共享文件处理**　M 负责在 `GHGalaxyGameState.h/.cpp` 中接入目录复制，B 提供数据结构和发布函数。调试注册、目录生成脚本和现有测试文件有并行修改时，B 提供所需差异，M 统一合并。A 不直接改旧服务入口，M 在同一批切换调用并移除等价旧分支。子 Agent 不同时启动 UBT、修改同一安装目录或抢用同一联机端口。

| 批次 | 主 Agent | A | B | C | 允许进入下一步的条件 |
|---|---|---|---|---|---|
| 0 | M0 记录基线，约定接口 | 只读盘点 | 只读盘点 | C1 查版本 | 已确认写入范围和现有回归基线 |
| 1 | M1 建立最小分派与测试入口，保留旧调用 | A1 复现，A2 拆动作类 | B1 定义和校验，保留旧函数签名 | C1 补缺口检查、准备干净副本 | A、B 的新增文件可编译，C 已给候选结论 |
| 2a | 先合 A，验证原六项内容 | A3 拆营地事务，A4 回归 | B2 并行写新试算函数及等价测试，暂不替换旧调用 | C2 核实发布、更新锁或记录待发布 | 旧内容通过 A 的新执行路径，B 的六项对照一致 |
| 2b | M2 合入协议、目录同步、调用和提交逻辑 | 检查新旧请求的分派和版本依赖 | B2 切换旧函数，B3 接界面与用例 | C3 准备干净验证环境 | 每条请求只有一套生效路径，新增条目可以从面板操作 |
| 3 | M3 统一构建、联机、交付 | 修业务失败 | 修配置失败 | C3 配合锁定验证 | 每条线独立签收。未发布可交付本地结果，C 不得标为已完成 |

**M1、M2 交接清单**　M 在开工记录中填好下表的最终签名和测试名。需要改动其他组的接口时先发给 M，避免多人各写一份适配代码。

| 交接方向 | 生产方提供 | 消费方保证 |
|---|---|---|
| A → M | 从操作到领域的显式映射、每条操作所需版本、检查函数、返回值和可写状态 | M 统一调用。立即执行的动作不进入库存提交流程，候选库存和进度仅由一处提交 |
| B → A、M | 按 ID 查询只读定义、生成有效报价、从副本试算交易和配方。返回失败原因与实际投入产出 | M 传入权威目录和当前库存，A 校验对应业务条件。界面预览不预扣，不将客户端报价直接传给提交函数 |
| A、B → M | 新增场景名、启动参数、进入条件、每端断言、超时和失败日志 | M 注册脚本，先检查场景能被发现，再保存三端原始结果 |
| C → M | 候选 SHA、远端引用、游戏侧安装路径、缺失列表和消费测试名 | M 确认发布证据并安排构建时段，最终核对 UE 链接目录和测试时所用副本 |

<a id="services"></a>
## 4. A 线　拆分业务入口，消除无关状态冲突

### A1　先证明交错问题

1. 从 [`UGHJourney::Send`](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Journey/GHJourney.cpp) 到 [`FGHJourneyService::Decide`](../GalaxyHaven/Source/GalaxyHavenServer/Private/Journey/GHJourneyService.cpp) 追踪请求。记录发出时和裁决时的请求号、角色代次、按压号、目标代次、个人进度、库存、布局、动作帧及结果。
2. 测试中先开工并成功按下近战，保留一份松键意图。让工单在服务端进入 `Ready`，保证只有个人进度版本变化，再提交保留的请求。不要依赖固定睡眠碰运气。可用现有测试入口保存旧版本，在收到完工通知后构造同一序列，用服务器日志证明先后顺序。
3. 对照组保持条件相同，改成换武器、角色换代、目标换代、错误按压号或已取消的按压。只放行无关状态变化。记录改造前结果，若当前版本已修复，保留回归测试即可。

### A2　分离战斗、移动与骑乘

M1 保留 `UGHJourney::ServerAct` 的请求编号、回执、重放和动作校正，保留 [服务端委托绑定](../GalaxyHaven/Source/GalaxyHavenServer/Private/GalaxyHavenServerModule.cpp)。`Decide` 只做公共前置检查、明确分派和结果返回。A 提供按业务拆分的服务端私有函数，优先沿用现有动作组件和 GAS。

公共前置检查只取专服、权威、控制器与当前角色绑定、世界就绪和操作合法性。分支按需获取营地、库存、任务状态等。同步检查客户端 `Send` 的无条件库存依赖，避免服务端已解耦而客户端仍发不出请求。角色授权、动作准入、有效距离、遮挡和资源检查维持原本语义。

| 处理范围 | 现有操作 | 必须核对的内容 |
|---|---|---|
| 近战 | `Charge / ReleaseCharge / CancelCharge` | 当前角色与生命代次、按压编号、锁定目标及代次、实际手持状态和动作规则。保留合法无目标空挥。取消只作用于匹配的按压或缓存 |
| 训练 | `Guard / MultiHit` | 开发服开关、营地训练兽身份、遭遇代次、练习动作条件 |
| 移动与骑乘 | `Dash / Mount / Dismount` | 已学习、当前体力与冷却、移动状态、骑乘位置及工具冲突。下车路径不受营地或库存变化阻断 |
| 营地和遭遇 | `Open / Hunt` | 当前世界、已有营地、站点距离及生成条件。已连接的重复打开保持原版本 |
| 内部击败 | `Defeated` 及内部 `Attack` | 客户端直接提交 `Attack` 必须拒绝。确认参与者后按遭遇代次去重，抽取结果和任务推进各一次 |

**近战边界**　战斗不比较无关的 `Journal / Inventory / Layout / PriceVersion`，仍按[动作组件](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Action/GHActions.cpp)和[接触判定](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Combat/GHMeleeContact.cpp)复核权威状态。若原先依靠某个粗粒度版本防止武器被替换，先补等价的手持身份或代次校验。保留松手拒绝后清理本次按压的行为，旧号不能清掉新按压。疾步仍由 [GAS](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Abilities/GHAbilities.cpp) 扣费和施加冷却。

### A3　拆分营地事务，保留一次提交

| 处理范围 | 现有操作 | 校验与写入边界 |
|---|---|---|
| 采集 | `Harvest / Mine` | 点位版本、库存和布局、距离与容量。提交成功才减余量 |
| 生产与建厂 | `Start / Collect / BuildMill` | 开工核对配方、工单、设施和库存。建厂额外核对建造版本、费用、地基和占位。领取按已存工单身份、阶段、地点和容量处理，不按新配方重算 |
| 制作与换装 | `Craft / Wear / Remove` | 制作核对配方与库存。换装核对实例、格位、冲突和最终容量。满包拒绝不丢装备 |
| 交易 | `SellMetal / SellWood / BuyBrick / BuyMetal` | 对应商品与有效报价、可用余额、库存、布局、距离。钱包与货物一起生效 |
| 委托与战利品 | `Accept / TurnIn / Loot` | 接取锁定目标与奖励，交单按原快照。战利品使用已抽取结果，入包成功后才移除待领记录 |
| 学习 | `Learn` | 学习资格、报价、余额和授予结果。授予失败不扣款，成功后无可失败的后置扣款步骤 |

- 由 M 调用 A 的处理函数。把只读上下文和候选变更分开，允许按需传入库存及个人进度副本。保留 `FGHJourneyService` 对 `UGHJourney` 的现有访问边界，不向所有领域开放可写 `Journal`、掉落队列或计时器。只读分支避免复制整份背包。
- 先试算，校验版本和溢出，确认全部可提交后再写入。沿用 `CommitSnapshot`。建厂如需先生成临时 Actor，失败时销毁并解除关联。扣料成功后才启动计时器。已提交后再发手势和通知。失败不能留下半笔资产或重复副作用。
- 每个分支列出相关版本。已有 `Journal.Revision` 可继续承担复制和确实依赖整份日志的请求。若两种无关业务仍会互相拒绝，优先使用已有 `OrderId`、阶段、点位、遭遇或报价版本，必要时只为受冲突影响的状态新增独立修订号。不能通过整体删除旧版本校验来消除失败。
- 未知枚举、非法定义和未授权内部操作统一拒绝。枚举末项比较、`default` 转交易以及界面用 `>= Dash` 推断动作类型的写法改成显式分类。新增操作要有唯一处理者，未注册时拒绝。

### A4　验收与交接

- [ ] 每个现有 `EGHAction` 均有唯一的路由测试。公共入口不包含配方、交易、授予、攻击时机等业务计算。没有复制到新文件后继续保留的旧执行分支。
- [ ] `JourneyIsolation` 验证工单完工与松键交错。合法请求只出招一次，接触最多结算一次，工单仍可领取。A1 对照组不造成非法伤害。另一客户端看到正确动作和结果，看不到私人账目。
- [ ] 相同编号相同内容返回原业务结果，动作校正取最新帧。同号改参拒绝，超出 32 条窗口的旧请求不重新执行。不同请求号重复领取同一工单仍只给一份。
- [ ] 保留原有错误原因、失败后的状态和允许的清理动作。增加未授权内部攻击、过期库存、余额不足、满包、最后一份资源争夺、锯木厂失去支撑和重复击败通知用例。
- [ ] 对比拆分前后同一批操作的专服处理耗时和库存副本次数，至少覆盖松键、开工和交易。无法测量时写明环境限制。

<a id="content"></a>
## 5. B 线　让配置决定商品和配方

### B1　定义、装载与验证

**首批选型**　沿用 [`UCLASS(Config=Game)`](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Combat/GHTrainingRules.h) 和 [DefaultGame.ini](../GalaxyHaven/Config/DefaultGame.ini)。在 Gameplay 的 Journey 目录新增小型定义表。服务端启动时读取，按世界生成经过校验的只读目录。结构变化随新会话生效，运行时数值覆盖继续使用 [GHJourneyParams.inl](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Debug/GHJourneyParams.inl) 及现有 F10 通道。

| 定义 | 建议字段 | 必须拦截 |
|---|---|---|
| 公共字段 | 正整数 `DefinitionId`、类型、显示名、显示顺序、适用站点、启用状态 | 重复 ID、数组下标充当 ID、未知类型、缺少关联、无效站点 |
| 商品 | 买入或出售、材料键、每次数量、最小货币单位的单价、可选的现有调参键 | 方向错误、未知材料、非正数量或单价、越界和乘法溢出 |
| 配方 | 即时或工单、输入材料列表、产物及数量、工作时长毫秒、允许的工位 | 空投入、非法产物、数量汇总溢出、错误时长、配方与工位不匹配 |
| 调参绑定 | 每个数值使用常量或经过允许的调参键，两者只选一项 | 类型、单位、上下限或生效领域不匹配。不得按任意字符串读写调试参数 |

材料键映射到[现有材料表](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Inventory/GHMaterials.h)，保持原库存索引顺序。首批工单支持已有木材到木板的加工方式和新增的同类条目。即时制作保留勘探背包的独立实例和格位语义。对当前无法执行或退款的材料组合，在加载时拒绝，不能读入后默默按木材处理。

加载失败要报告配置段、定义 ID、字段和原因。整批通过后才发布。测试重载失败保留上个有效目录，首次启动无有效目录时禁用相关交易或制作并明确报错。不要阻塞无关的移动和战斗。目录、索引和调试覆盖按世界隔离，禁止在每帧或每次点击时读文件。

### B2　把原有六项内容迁移到定义表

以下编号为建议值，M0 先检查现有编号占用。默认数值来自当前调试参数，迁移后仍沿用原键和生效时机。

| 建议 ID | 原入口 | 默认结果 | 应保留的参数键尾名 |
|---|---|---|---|
| 1001 | `SellMetal` | 出售 2 金属，增加 20 星币 | `SellMetalCount / SellMetalPrice` |
| 1002 | `SellWood` | 出售 2 木材，增加 4 星币 | `SellWoodCount / SellWoodPrice` |
| 1003 | `BuyBrick` | 减少 10 星币，获得 1 砖块 | `BuyBrickPrice` |
| 1004 | `BuyMetal` | 减少 15 星币，获得 1 金属 | `BuyMetalPrice` |
| 2001 | `Start` | 扣 2 木材，3 秒后可领 1 木板 | `OrderWood / OrderPlanks / OrderDurationMs` |
| 2002 | `Craft` | 1 木板与 1 金属制作 1 件勘探背包 | `GearPlank / GearMetal` |

1. B 提供按 ID 查询、报价、配方预览和候选库存试算。继续调用 `economy::quote`、`crafting::plan_recipe` 和现有库存布局规则。已有 `Price(Action)`、`Recipe(bool)` 等入口在迁移期只做默认 ID 映射，迁移调用方后删除不再需要的包装。不得保留第二套价格或配方常量。
2. M2 为同类商品和配方提供通用操作，建议 `Trade / StartRecipe / CraftRecipe`。每种行为只有一个入口，新增条目不增加枚举。保留原枚举值，旧调用发出前归一到已知默认定义。兼容旧请求时，只允许旧操作与固定条目对应，禁止通过旧入口绕过报价、库存、站点或禁用检查。
3. 在 [请求与回执](../GalaxyHaven/Source/GalaxyHavenGameplay/Public/Journey/GHJourney.h) 增加稳定条目 ID 和必要的目录版本。请求仍带本次有效报价版本。客户端不能指定价格、产量、消耗或任意材料。`Sent` 每次构造先重置无关字段，编号保持单调。重放比较包含新字段，同号换 ID 或版本必须冲突。回执和等待提示能区分同类不同条目。
4. M 将已校验的公开目录及其修订号通过 [GameState](../GalaxyHaven/Source/GalaxyHavenGameplay/Private/Galaxy/GHGalaxyGameState.cpp) 同步，覆盖晚加入。只发客户端需要的展示和预览数据，私人日志仍仅复制给主人。目录未到或已过期时禁止用旧价格确认。F10 覆盖由服务端产生对应领域的新报价版本，客户端显示值和版本取自同一有效快照。无关领域调参不能使松键或领取失效。
5. 服务器按稳定 ID 重新查定义并复核类型、站点、距离、权限、版本和持有状态，再交 A3 提交。已开工单记录条目 ID、实际扣除、实际产出、时长和工单号。运行中改变参数不修改旧单。失去地基时未完成退原料，已完成保留成品。满包时保留待领结果，重试不重算。
6. B 将面板的固定商品和配方按钮改成按站点及排序字段生成，显示数量、费用、产物、时长和拒绝原因。顺序相同时按 ID 排序。目录更新时刷新，避免逐帧重新建表。原来的穿戴、交单、学习、领取等独立操作保持可用。

### B3　通过只改配置的实验签收

第一次用原始配置完成六项等价测试。第二次复用同一份已编译程序，仅在隔离测试配置增加下列两行等价数据。不得为这两个 ID 增加 C++ 分支、特制按钮或正式服默认条目。

| 测试条目 | 初始状态和操作 | 预期 |
|---|---|---|
| `1091` 买木板 | 余额 20，买 1 木板，单价 7 | 两端看到同一报价。买方余额 13、木板增加 1。旁观者库存不变 |
| `2091` 批量锯木 | 3 木材，消耗 3 木材，2000 ms 产 2 木板 | 开工剩 0 木材。完工后只入包 2 木板。满包重试、工单重发、改价不重复结算 |

- [ ] 测试配置通过专用测试启动参数或隔离副本载入。客户端不预装新增条目也能从服务端看到正确内容。恢复默认配置并重新启动后测试条目消失。
- [ ] 交换配置顺序不改变 ID 含义。同号改条目、伪造 ID、错误操作类别、关闭条目、旧报价、无权限和非法数量全部拒绝。记录拒绝前后的余额、库存、版本、工单、计时器与相关世界对象。
- [ ] 重复 ID、未知材料、异常调参键、超范围值及溢出均可定位。新单使用新值，旧单与旧奖励保持快照。通过默认服、调试服和晚加入场景。
- [ ] 交付一页以内的新增商品和配方操作说明，包含真实可复制的配置、验证命令和常见错误。明确新增物品种类或全新行为仍需对应的执行代码。

### B4–B7　后续配置迁移卡

B3 通过后按下表独立派工。先复用现有内容做等价迁移，再用一条新增定义验收。每卡只迁移已有行为能表达的内容。多人同时开发时按领域独占文件，目录注册、公共类型和跨域测试统一交 M 合并。

| 卡片 | 前置与负责区域 | 必须完成的实例和拒绝用例 |
|---|---|---|
| B4 物品、装备、武器 | B3 后，Inventory、Planet 装备及 Combat 武器参数 | 将物品身份、允许槽位、攻击形状、窗口和资源引用分开。用同一挥砍行为新增武器变体，验证换装、延迟松键、非法槽位和旧攻击快照 |
| B5 技能、效果 | B3 后，Abilities、Action、Combat。涉及武器时等待 B4 | 学习费用、消耗、冷却与现有 GAS 行为关联。新增同类技能定义，验证重复学习、资源不足、打断与只扣一次。效果仅迁移已有类型 |
| B6 任务、怪物、掉落 | B3 后，Journey、Combat、Rewards。新物品引用等待 B4 | 将任务目标、奖励、怪物属性与掉落表通过稳定 ID 关联。新增同类委托，验证同场贡献、重复击败、满包重领及旧任务奖励保持 |
| B7 建筑、生产设施 | B3 后，Building、Journey 生产。扩展材料先确认 B4 映射 | 用相同几何与支撑行为配置变体，核对客户端预览和服务端费用。支持新产物前补齐工单投入、产出、退款和容量的通用快照，复测拆厂、补建和晚加入 |

<a id="csv"></a>
### B8　CSV 与 UE 原生 DataTable 标准化

**目标**　B1–B7 的业务内容统一以 GalaxyHaven 的 `GameData/<领域>/*.csv` 为唯一可编辑来源。使用 UTF-8，首列 `Name` 为唯一行名，业务编号沿用原 ID。每张表声明继承 `FTableRowBase` 的行结构。变长用料与掉落明细通过外键关联，列名与行属性对应。保留 UE 引擎设置、建造基础参数和 F10 的 `DefaultTuning.ini`，不再保留旧业务 INI 回退。

| 负责方 | 迁移和验证范围 |
|---|---|
| B8.1 | B1–B3 商品、配方及 B7 设施、墙体、材料明细，检查报价、错站、退款和拆厂补建 |
| B8.2 | B4 物品、穿戴、武器攻击及外观，检查槽位、资源、攻击键与两端版本 |
| B8.3 | B5 技能、效果和 B6 任务、怪物、掉落，检查引用、权重与专服私有数据 |
| M | 统一表加载、编辑器批量导入和只读校验，移除旧业务段、登记 Cook 目录，更新脚本、配置说明和最终验收 |

1. 用 UE 原生导入器将全部 CSV 转换为候选 DataTable。先检查表头、类型、空值、重复键、跨表引用和业务约束，全部有效后才更新 `Content/GalaxyHaven/DataTables` 下的资产。导入失败给出定位信息，不发布错误配置。提供源文件与已生成资产一致性检查。
2. 运行时从 DataTable 建立现有目录，沿用稳定 ID、服务端裁决、公开值同步、F10 绑定与在途快照。测试变体独立存放，普通会话不加载。新增同类条目只需改表、导入并重启对应进程。已打包版本需要更新烘焙资产。
3. 用当前环境增量构建 Editor，检查自动导入、异常数据拒绝、重复运行和资产一致性，运行工程检查、工具测试、领域自动化及一服双端快速回归。覆盖默认内容、变体、调参、晚加入、拆厂、补建和奖励。独立 Server 保持暂停。

<a id="b9"></a>
### B9　统一参数来源和 F10 调参

**目标**　每个稳定键只有一个默认值来源。业务内容继续使用 CSV 和 UE 原生 DataTable。移动、镜头、输入、动作窗口及全局规则由 UE 配置结构和参数注册表提供。网络、渲染、世界启动等原生设置保留引擎配置入口。F10 既能调业务数值，也能调没有 CSV 的手感参数。

| 并行任务 | 修改范围 | 交付条件 |
|---|---|---|
| B9.1　业务表 | GameData/Tuning/Business.csv、原生行类型、共享参数元数据 | 把经济、生产、建筑、战斗、技能、任务、怪物和掉落现有的 29 个稳定键迁出硬编码。原业务表仍按稳定键引用，同一数值只维护一次 |
| B9.2　设置 | 训练战斗、世界建造和角色手感 | 移除互相覆盖的默认值，配置结构从唯一声明初始化。开关调试工具不改变玩法基线 |
| B9.3　客户端 | F10 窗口、本机选项和预设 | 依据注册元数据自动收集允许调试的项，显示值来源、当前值和基线，保留输入、撤销、恢复和本地偏好 |
| M　集成 | 统一读取、导入与校验、项目保存、网络、回归和文档 | 全量候选校验、世界隔离、服务端权威、晚加入与重置，核实提交边界 |

1. **来源登记**　F10 键保留原稳定名称、范围、单位、作用域、应用时机和传输编号。注册为业务源的键只保留元数据，数值只在 Business 表登记。普通业务行中的字面量归该单元格所有。只有明确允许调试并接入业务消费的字段才能写入，ID、枚举、资产路径和协议常量不开放任意写入。
2. **导入与运行**　所有 CSV 在一次候选批次内校验，拒绝未知、漏填、重复、类型错误、越界和跨字段冲突。候选数据仅在校验期间可见。服务端、客户端和无世界的目录校验均从同一来源解析，游戏运行时只读已导入资产。热路径按编号取已解析的值。
3. **覆盖与重置**　按世界保存基线与覆盖。F10 修改仅对当前会话生效，重置回该世界的真实基线。保留原有首端显式保存非业务设置的能力。保存不得把 CSV 键写入 DefaultTuning.ini，旧文件中的业务键给出诊断并跳过，其他合法设置继续生效。个人显示和操作偏好保持独立，项目默认值不写入个人档案。
4. **联机**　玩法参数由专服复核权限、版本、范围及组合约束，成功才批量发布。第二端和晚加入客户端接收权威基线与生效值。镜头等本机项互不传播。维持在途动作、工单和任务的快照规则，Shipping 和 Test 关闭调试写入。
5. **验收与回退**　运行工程与调参索引检查、工具测试、Editor 增量编译、原生表导入及只读检查、相关自动化和一服双端快速验收。覆盖旧 INI 同名项、CSV 只读、设置显式保存、重置、晚加入和本机隔离。独立 Server 继续暂停。回退时同时回退 B9 代码、CSV 和对应资产，保留开发者个人设置和其他未提交工作。

#### B9.4　复查与收尾

本轮按注册表和实际消费点复查 317 项参数，其中业务 29 项、非业务 288 项。默认值、项目显式设置、当前世界权威值、玩家选项和 F10 会话覆盖分开处理。保留原有稳定键和传输编号。

| 子任务 | 落地方式 | 核对方法 |
|---|---|---|
| B9.4.1 建筑输入与地形 | 四个控制台变量和地形快照由 `GH::Defaults` 初始化。控制台值变化更新本机基线，保留项目显式设置和会话覆盖 | 检查 F10 开关、控制台修改与撤回、连续建造及双端地形操作 |
| B9.4.2 容量与属性 | 背包容量、材料校验、角色生命和体力共用声明。权威端开局读取所在世界的参数。转移算法接收调用方传入的容量和批量 | 核对无世界快照、角色出生值、双端背包副本和 C++ 转移测试 |
| B9.4.3 全量审查 | 对照参数域、索引、初始化代码和读取分支，清理星球直径的独立常量和废弃的怪物近战距离。移动默认快照与调参路径已共用同一组声明 | 静态检查确认消费点，运行时再核对基线。星球地表种子随地图生成，帧率及网络模拟沿用各自进程的启动值 |
| B9.4.4 实际值与显示 | 挖掘、填充与隧道各自设置基准半径。实际半径为基准加相对档位乘步长，限定 10～600 cm | 验证默认档、增减档位、步长变化、非法档位、重置和旧预览快照 |
| B9.4.5 常态与调试回归 | `DebugSave` 与 `TuningRestart` 共用隔离配置，对照声明、项目设置和真实地表种子逐项核对 313 项基线 | 另 4 项为本机帧率与网络模拟，不要求不同进程的启动参数一致。独立 Server 维持暂停 |
| B9.4.6 CSV 注册检查 | [调参检查](../GalaxyHaven/Tests/check_debug_catalog.py) 按 11 张表的 20 个业务列查引用，忽略注释。新增可调列需同步 `BUSINESS_FIELDS` | 拒绝无引用业务键、未知键、重复键与不合法默认值。逐列允许的键和跨字段约束由 UE 导入校验。详见[扩展配置与验证](../GalaxyHaven/README.md#扩展配置与验证) |

<a id="b10"></a>
### B10　配置系统完善

**目标**　沿用 B9 的 CSV、原生 DataTable 与 UE 参数声明。业务默认值仍由原表提供。当前世界的有效值同时供界面、操作预判和权威结算使用。F10 继续提供会话覆盖、重置和允许的显式保存。玩家偏好与本机表现不随玩法参数复制。

| 派工 | 范围与责任 | 交付条件 |
|---|---|---|
| B10.1　业务读取 | 排查背包、交易、建筑和角色界面与玩法判断中重复写死的费用、数量和门槛。沿用已声明的规则和常量 | 私人箱子的提示、点击和扣料共用本局报价。验证木材费用 1、3 及不足、恰好够用的边界 |
| B10.2　普通联机 | 在无调试权限的普通局同步服务端玩法参数，校验参数结构和版本，处理初次连接、晚加入、移动预测与在途变更 | 用不同的服务端和客户端设置验证两端采用专服基线，保留本机镜头偏好。旧版本不得回滚新值，普通玩家不得获得 F10 写权限 |
| B10.3　蓝图用料 | 墙体记录实际加固方案，蓝图采集、序列化、预览、放置、补建和服务端结算统一使用已发布的墙体目录及版本 | 按新增件逐项汇总用料，一次扣除。覆盖钢板等多材料、混合墙、余额不足、版本变化、旧蓝图和非法方案。旧图不能确定费用时拒绝并提示重新采集 |
| B10.4　容量约束 | 统一校验商店、工单、设施、墙体、箱子、掉落与材料上限。覆盖 CSV 候选、项目设置和 F10 对数量或容量的修改 | 上限为 10 时拒绝一次耗木 11 的配方。等于上限可用。不得破坏已有库存、待退材料和待领取成品，错误批次不升版、不部分生效 |

**并行边界**　四项按表中范围分别提交。B10.2 负责共享参数快照，B10.3 使用权威墙目录，B10.4 使用实际生效的目录及候选值。集成人统一合并共享头文件、更新调参索引、测试入口和说明。先做静态及工具检查，再用同一环境增量构建 Editor，执行数据表只读检查、相关自动化和一服双端快速验收。独立 Server 继续暂停。

**第二批实施范围**　远程武器、怪物与 F10 展示并行开发，集成人负责导入检查、目录扩容和联机验收。武器与怪物分别生成对应版本的业务表资产和调参索引。

| 派工 | 交付目标 |
|---|---|
| B10.5　远程武器 | 按武器定义独立配置伤害、射速、弹匣、装填、射程和命中参数，解除枪械与长弓的隐式绑定 |
| B10.6　怪物 | 用统一定义表达训练和野外生物的属性、行为选择、刷新和掉落，允许同一行为有多种数值 |
| B10.7　F10 展示 | 显示实际来源、适用模式和生效时机，明确练习专用护甲等限制 |
| B10.8　导入与扩容 | 统一静态引用与 UE 导入检查入口，评估扩展目录行数对复制、分页和性能的影响 |

<a id="lock"></a>
## 6. C 线　修复版本并防止再次脱节

### C1　复核接口差异，补上构建前检查

编制时锁定版本为 `f1b69f810182b167e062e6b248ba282f1568210b`。可优先核对候选 `aa476471edc40c4c048dde6eedc62ffd9b928db9`，它包含楼板支点判定，直到 `2f5225e` 之间只有计划文档变化。这个候选尚未在本任务中确认已发布。实施时优先选择已发布、覆盖当前实际接口且通过验证的提交。

从 GameTools 根目录执行下面的只读诊断。该脚本比较当前游戏正式源码的直接引用和 Git 树。编制时旧锁缺建造 3、战斗 3、结构破坏 4、体素 2 个头文件。若数量变化，按实际列表调查。

```powershell
$lock = (Get-Content -Raw ../GalaxyHaven/dependencies.yaml | ConvertFrom-Json).gametools.revision
$used = @(rg --no-filename --no-line-number -o --replace '$1' '^\s*#\s*include\s*[<"](gametools/[^>"]+)' ../GalaxyHaven/Source -g '!**/Tests/**' -g '!*Test.cpp' | Sort-Object -Unique)
if ($LASTEXITCODE -ne 0 -or !$used.Count) { throw "没有读到游戏的 GameTools 引用" }
foreach ($rev in @($lock, 'HEAD')) {
    $files = git ls-tree -r --name-only $rev -- modules
    if ($LASTEXITCODE -ne 0) { throw "本地没有提交 $rev，请在独立副本复核" }
    $headers = $files | Where-Object { $_ -match '/include/gametools/' } | ForEach-Object { ($_ -split '/include/')[1] }
    $missing = @($used | Where-Object { $_ -cnotin $headers })
    Write-Output "$rev  引用 $($used.Count)  缺失 $($missing.Count)"
    $missing
}
```

C 负责把防回退检查放进游戏仓库现有构建流程。

1. 现有 [Tests/check_layout.py](../GalaxyHaven/Tests/check_layout.py) 检查锁的格式与工程结构。保留它可离线运行的特性。补测试覆盖错误 SHA、工作树有改动、开发模式提示继续、锁定模式拒绝、缺失头文件和安装目录残留旧文件。用临时目录或模拟数据，禁止改动真实依赖来制造失败。
2. 在 `workspace.py build tools` 安装后，使用 Python 标准库检查 `Source` 中实际引用的 `gametools/...` 路径，覆盖正式与测试源码。对照本次安装清单及实际文件，不能因为历史文件留在磁盘就放行。失败列出引用文件、缺失头文件、锁定 SHA、实际 SHA 和安装路径。日常构建不增加联网或 `rg` 依赖。
3. [Tests/CMakeLists.txt](../GalaxyHaven/Tests/CMakeLists.txt) 目前主要消费 Inventory、Math。新增链接实际安装包的 C++20 小程序，至少调用 `collect_hit_slices`、`supports_load` 及一个实际使用的建造、体素接口，断言预期结果。避免只包含头文件或仅检查文件存在。覆盖“头文件齐全但库缺符号”的失败路径。
4. 新增检查先在隔离样本上证明确实能拦截问题，再用当前候选验证通过。旧锁缺文件属于接口问题，当前工作树与锁不符属于版本问题，日志应分别指出。

### C2　确认已发布，再更新依赖锁

- 从 `dependencies.yaml` 读取声明的仓库地址。在新建且此前不存在的临时目录，直接从该远端克隆完整仓库，确认候选提交能从远端分支或标签取得。记录引用名和完整 SHA。本机 `HEAD`、旧的 `origin/main` 缓存或本地克隆成功均不能证明远端已发布。
- 如无满足条件的已发布提交，交付所需最小提交范围、缺口与本机构建记录。由已有发布授权的负责人核对待发布历史，完成发布后重新从远端取证。未授权时不推送，禁止用本地路径替代仓库地址。A、B 可继续使用开发模式。
- 条件满足后，M 复核所选版本，C 仅更新 `dependencies.yaml` 中 `gametools.revision` 的 40 位提交号。保持路径、仓库地址、静态库类型和引擎配置不变。若别人已更新依赖，先验证新值，禁止覆盖回较旧候选。

### C3　用干净副本复现

临时任务书本身可能使本地 GameTools 工作树不干净。保留它及用户的其他文件。使用 C2 从远端获得的新副本，检出候选提交并确认 `git status --porcelain` 为空。游戏侧用包含本次改动、无旧安装产物的隔离验证目录完成最终复现，避免旧的 `BuildArtifacts` 影响结果。

在 GalaxyHaven 根目录运行下列 PowerShell。先将 `$cleanTools` 赋为 C2 的干净副本绝对路径，将 `UE_ROOT` 指向已有引擎目录。只在当前进程临时设置依赖路径。

```powershell
$expected = (Get-Content -Raw dependencies.yaml | ConvertFrom-Json).gametools.revision
if (!$cleanTools -or !(Test-Path -LiteralPath $cleanTools -PathType Container)) { throw "请指定 C2 的干净副本" }
$actual = git -C $cleanTools rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $actual -ne $expected) { throw "干净副本与依赖锁不符" }
$dirty = git -C $cleanTools status --porcelain
if ($LASTEXITCODE -ne 0 -or $dirty) { throw "依赖副本不可用或有改动" }
$previous = $env:GAMETOOLS_ROOT
try {
    $env:GAMETOOLS_ROOT = (Resolve-Path -LiteralPath $cleanTools).Path
    python3.14 Scripts/workspace.py build tools --locked
    if ($LASTEXITCODE -ne 0) { throw "锁定构建或安装包消费失败" }
    python3.14 Scripts/workspace.py build all --locked
    if ($LASTEXITCODE -ne 0) { throw "UE 锁定构建失败" }
} finally {
    $env:GAMETOOLS_ROOT = $previous
}
```

- [ ] 记录远端可取证据、构建实际使用的路径、完整 SHA、平台、工具链、CTest 和 Editor、Game、Client、Server 各目标结果。
- [ ] 已验证错误版本和脏副本在锁定模式下被拒绝，普通开发模式仍允许匹配接口的本机工作树并明确提示偏离。
- [ ] 指向候选的普通开发构建成功不能代替锁定构建。未获发布授权、远端不可达、缺工具链或 UE 目标未验证时，分别标记对应步骤。

<a id="verify"></a>
## 7. M3 联合验收

### 7.1 合并检查与现有命令

由 M 统一执行，命令失败即记录退出码和首个原因。子 Agent 在不共用构建输出的情况下可先做独立测试。以下采用本机 PowerShell，其他环境使用对应 Python 3 和引擎路径。先确认 CMake、CTest 与游戏所需的工具链可用。

**GameTools 根目录**　确认候选库独立构建、测试与安装通过。候选与当前 HEAD 不同时，须在候选副本再执行一次。

```powershell
cmake -P build.cmake
git diff --check
```

**GalaxyHaven 根目录**　以下为开发模式回归。C3 的 `build all --locked` 已覆盖同一合入版本时，不必重复编译。正式联机证据应来自对应的已编译目标。

```powershell
$env:UE_ROOT = (Resolve-Path ../ThirdPart/UnrealEngine).Path
python3.14 Tests/check_layout.py
python3.14 Tests/check_debug_catalog.py
python3.14 Tests/check_debug_isolation.py
python3.14 Tests/test_debug_replay.py
python3.14 Scripts/workspace.py build tools
python3.14 Scripts/workspace.py build editor
git diff --check
```

**联机回归**　使用 [verify_journey.py](../GalaxyHaven/Tests/verify_journey.py) 按场景启动新专服和两个独立客户端。`Server`、`ContactServer` 和 `DebugServer` 是服务端自动化，单独记录，不能代替双端结果。

```powershell
python3.14 Tests/verify_journey.py Server ContactServer DebugServer
python3.14 Tests/verify_journey.py AirCombo MeleeInput MeleeCancel HitFeedback HitRace Actions Mount Guard MultiHit
python3.14 Tests/verify_journey.py CraftAndWear HarvestRace FightAndLoot QuestTradeSkill TransactionReplay Mill ProductionPose
python3.14 Tests/verify_journey.py BlueprintMill DebugDomains DebugLateJoin DebugReplay
```

**待新增场景**　A、B 分别交付测试代码，M 负责把场景名、测试服开关、日志断言和失败退出码注册进脚本。注册后执行，若已有同等覆盖则在交付单写明替代测试及断言。

```powershell
python3.14 Tests/verify_journey.py JourneyIsolation Catalog CatalogReject CatalogLateJoin
python3.14 Tests/verify_journey.py JourneyIsolation TransactionReplay Catalog --lag-ms 80 --variance-ms 20
```

### 7.2 必须保留的证据

| 验收场景 | 专用服应证明 | 甲、乙两端应证明 |
|---|---|---|
| `JourneyIsolation` | 工单与松键交错顺序明确，合法输入只执行一次。失效目标、换代和取消后不补击 | 甲校正到权威动作，乙看到对应出手。甲能正常领取，乙无法看到甲的私人数量 |
| `TransactionReplay` 和 `HarvestRace` | 重放、同号改参和过期请求正确区分。最后一份资源只结算一次 | 一人成功一人拒绝，库存合计守恒。失败后可按新版本重试 |
| `Catalog` | 六个旧条目和两个测试条目有明确 ID、报价、实际扣付和版本。无重复扣款 | 两端都能从实际面板选择新增条目，预览与同快照结果一致，余额和库存彼此隔离 |
| `CatalogReject` | ID 冲突、禁用、错误类型、旧版本和满包拒绝，状态不变。旧工单退款或领取沿用原值 | 拒绝原因可见，刷新后可继续。调参前开工和调参后开工分别核对 |
| `CatalogLateJoin` | 甲在场时调整有效参数，乙稍后进入，专服只发布有效公开目录 | 乙看到当前价格，旧价请求被拒绝。不会出现重复按钮、空按钮或甲的私有进度 |
| `BlueprintMill` | 原有失去支撑前后两种时序继续通过 | 未完工退原料、已完成领成品，重复操作不增加物品 |

每组保留测试名、客户端角色、种子、版本、实际命令、退出码和三端日志路径。延迟参数分别作用于发包端，不当作实测 RTT。禁止只凭进程退出、界面截图或单条成功日志签收。

<a id="handoff"></a>
## 8. 交付、回退与完工判断

**主 Agent 的合并顺序**　先接入可独立验证的 C1 和 A1 用例，再以旧配置完成 A 的分派与提交改造。随后切换到 B 的定义表、协议和 UI。C2 满足条件后单独更新依赖锁，最后用 C3 的产物跑 M3。若 C2 可提前完成，可先落锁并在 A、B 合入后重新验证最终版本。

**回退边界**　A 保留改造前的成功和拒绝样本，失败时只撤回尚未通过的处理分支。B 的协议、目录和面板作为一个兼容批次验证，坏配置保留最近一次有效快照。C 的锁改动独立审查，不能只回退到已知缺接口的旧 SHA 后继续发布当前游戏。任何回退只处理本任务变更，禁止使用整库重置或清空用户目录。

**子 Agent 交接模板**

```text
任务编号与负责人
基线提交、已经存在的改动
变更文件与接口，仍需主 Agent 接线的内容
已实现行为及未实现内容
用例、预期值、实际值、退出码、日志路径
拒绝前后哪些状态保持不变
性能实测或未测原因
剩余风险、依赖和回退范围
```

**主 Agent 签收表**　只在有对应证据时更改状态。实施结果另附简短记录，历史 `docs/` 保持原样。

| 项目 | 当前状态 | 签收标准 |
|---|---|---|
| M0 | 已复核 | 两库基线、写入人、原有失败和共享契约均已记录 |
| A1–A4 | 功能通过，耗时未测 | 路由覆盖全部操作，交错、取消、资产原子提交和重放回归通过 |
| B1–B3 | 已通过 | 原六项等价，只改配置新增两项，默认服、调试服、晚加入和异常输入通过 |
| C1 | 已通过 | 旧版本缺口可以复现，新增检查能拦截，候选安装包编译链接通过 |
| C2 | 已发布并落锁 | GameTools 远端 `codex/framework-rules` 可取得 `aa47647`，GalaxyHaven 的 `25cb77d` 已更新锁 |
| C3 | 独立 Server 暂停 | B4 前的干净副本已通过工具、Editor、Game、Client 锁定构建。独立 Server 在 527/1103 处按要求停止，四目标验收仍待完成 |
| M1–M3 | 开发模式通过 | 共享接线完成，最终版本的专服和两端回归证据齐全，无新增未解释失败 |
| B4 | Editor 增量编译与一服双端快速验收通过 | 新增同类剑和头盔，验证换装、非法槽位、迟到输入和旧攻击快照 |
| B5 | Editor 增量编译与一服双端快速验收通过 | 通过配置新增两条疾步类技能，验证独立授权和冷却、资源不足、打断、重复学习与请求重放 |
| B6 | Editor 增量编译与一服双端快速验收通过 | 按编号关联委托、训练兽和掉落，验证协作、重复击败、满包重领与旧单奖励 |
| B7 | Editor 增量编译与一服双端快速验收通过 | 石墙加固与地基设施按配置报价。核对两人竞建、砖坊专用工单、失厂退款、补建和晚加入 |
| B8 | 已迁移，Editor 增量编译与一服双端快速验收通过 | 16 张正式 CSV 与 16 个原生 DataTable 逐行一致，保留 F10、稳定 ID 和专服裁决 |
| B9 | 统一参数来源，Editor 增量编译与一服双端快速验收通过 | 29 个业务键只在 Business 表保存数值。317 项调参索引通过。覆盖项目保存、旧键跳过、恢复和授权同步 |
| B9.4 | 已清理复查发现的重复默认值并补充回归 | 当前工作区通过 Editor 增量编译及定向联机，待提交内容单独通过模块编译和只读表校验 |
| B10.1–B10.4 | 已分别提交，Editor 增量编译和一服双端快速验收通过 | 造箱与界面、普通联机参数同步、多材料蓝图、跨表容量约束 |
| B10.5–B10.8 | 已分别提交，Editor 增量编译和一服双端快速验收通过 | 远程武器、野外物种、F10 来源与时机、统一导入检查和目录分页 |

### B10 第二批实施记录

| GalaxyHaven 提交 | 实现与验证 |
|---|---|
| B10.5 `3baec89` | [RangedWeapons.csv](../GalaxyHaven/GameData/Items/RangedWeapons.csv) 用物品编号关联长弓与三把枪，37 个业务键各自控制战斗参数。保留 F10，通过 `Firearms`、`ArcheryInput`、`WildArchery`。此提交单独生成和核验 19 张表、273 行 |
| B10.6 `e5baab3` | [Monsters.csv](../GalaxyHaven/GameData/World/Monsters.csv) 共用训练兽和野兽定义，荒原狼、岩背狼分别绑定掉落组。生命、伤害和复活时间分别在出生、预警和倒地时锁定。`Wildlife`、`WildCombat` 和奖励自动化核对物种、战斗、个人掉落与委托隔离 |
| B10.7 `525bf34` | F10 显示基线来源、本局覆盖、作用范围、生效时机、练习限制与个人设置。`DebugCombat`、`DebugSave`、`TuningRestart` 和 `SharedRules` 覆盖练习开关、修改、保存、重置及普通联机 |
| B10.8 `2ae7d00` | `data` 和 `data --check` 先验证调参键、业务引用和索引，再由 UE 检查表和跨字段约束。每份公开目录最多 128 项，营地每页 16 项。单测覆盖启用 128 项、超限拒绝与旧版本不变。双端 `Catalog` 核对服务端发布 95 项、两端各翻 4 页并完成交易 |

- 对照 `844f228` 后的四个提交，分别验证调参索引。最终 342 项中有 69 个业务键，均有有效引用。工程检查 17 项、调参测试 6 项、GameTools 68 项和游戏侧 C++ 5 项通过。统一导入后只读核验 19 张表、284 行，写入 0 个资产。配置方法见[游戏配置手册](../GalaxyHaven/GameData/README.md)。
- 复用本机 Win64 Development Editor，隔离验证版本与最终提交核对 499 个源码、表、资产和工程文件，内容一致。6 组服务端自动化共 26 个不同用例，双端快速验收 10 个场景通过。调整枪击表现和奖励边界后复测相关用例。合并现有工作区后再次通过 Editor 增量编译、表核验、`CatalogLateJoin` 和 `Firearms`。未编译独立 Server。
- 调参索引改为逐个文件扫描。同机同一套 342 项定义各运行一次，索引生成从约 6.65 秒降至 0.085 秒，结果相同。目录只在更新或切页时重建当前页，网络仍整批复制。128 项的峰值带宽和帧耗尚未实测。
- 验收日志位于 GalaxyHaven 的 `Intermediate/B94-Review/Saved/Logs/B10-{rules,features,rerules,post}.log`，主工作区见 `Saved/Logs/B10-editor-merged2.log`、`B10-data-merged.log` 和 `B10-merged-net.log`。

### B10 首批实施记录

- GalaxyHaven 以 `b2c0e5c` 为基线，依次提交 `9d7989c`、`b019c13`、`ec1c427` 和 `844f228`。隔离副本复用本机 UE、工具链和本地角色资产，排除同时进行的其他改动。核对副本与最终提交的 520 个源码、配置、资产和工程文件，内容一致。
- 使用 Win64 Development Editor 增量构建四个游戏模块。工程检查 16 项、调参测试 5 项、GameTools 68 项和游戏侧 C++ 5 项通过。调参索引核对 317 项，其中业务 CSV 键 29 项。`data --check` 核对 18 张表、232 行，写入 0 个资产。
- `DebugServer`、`FacilityServer`、`QuestServer` 共覆盖 22 项不同的服务端自动化。修正测试中对视野基线和本机覆盖值的混淆后，重跑调参组 10 项均通过。材料数量覆盖等于上限、超过上限、拒绝后状态与报价版本不变。
- `SharedRules` 普通局两端角色速度均为 615 cm/s，造箱均需 3 份木材，本机视野分别保持 97° 和 101°。`DebugDomains` 验证调价和实际点击。`Catalog`、`CatalogLateJoin` 验证容量、旧报价、在途工单及晚加入。`DebugSave` 和自动续跑的 `TuningRestart` 验证 F10 保存及关闭调试后的重新连接。
- `BlueprintPlace` 验证钢板墙和石笼墙共扣 3 金属、1 铁矿、2 石材，过期报价被拒绝。`BlueprintRebuild` 和 `WallVariant` 验证补建、墙体同步与爆破。以上均以 Editor 一服双端通过。独立 Server、Cook、打包和全量回归未执行。
- 本机日志在 GalaxyHaven 的 `Intermediate/B94-Review/Saved/Logs/`，本轮文件前缀为 `B10-`。服务端自动化首次记录见 `B10-auto.log`，调参组复验见 `B10-debug.log`。双端记录见 `B10-multi.log` 和 `B10-save.log`。

### B9.4 收尾记录

- GalaxyHaven 提交 `e7fe017`。三个 Agent 分别处理地形、背包与角色、CSV 引用检查。主 Agent 负责建筑输入、跨模块审查、开关对照、集成和验收。业务表格式、稳定键与传输编号不变。
- `Tests/check_layout.py` 16 项、`Tests/test_debug_catalog.py` 5 组、`Tests/check_debug_catalog.py` 317 项通过。29 个业务键在可调列均有实际引用。开发模式使用平级 GameTools，`Scripts/workspace.py build tools` 通过 68 项库测试和 5 项游戏侧测试。
- 当前工作区 `GalaxyHavenEditor Win64 Development` 增量编译通过。执行 `python3.14 Tests/verify_journey.py --quick DebugServer DebugSave Terrain ContinuousPlacement --port 8834 --max-fps 60`。10 项服务端自动化通过。一服双端保存、重置、关闭调试重启与地形操作通过。两端在调试开启和关闭时各核对 313 项基线，普通地形场景三端种子 70435876、直径 200 m、网格校验值 `2d8891fe` 一致。连续建造按脚本使用一服一端通过。日志位于游戏仓库 `Saved/Logs/B94-quick-01.log`。
- 本次保留工作区原有材质、枪械与数据修改。排除它们的独立副本使用相同的本地引擎与依赖，四个 Editor 项目模块编译通过，工程检查、离线用例和调参索引通过，`data --check` 核对 17 张表、127 行、写入 0 个资产。联机验收使用当前工作区。未构建独立 Server，未运行 Cook、打包或全量联机回归。

### B9 实施记录

- GalaxyHaven 提交 `fa2bda7`。三名 Agent 并行处理可调业务键、UE 设置和 F10 客户端。主 Agent 负责接线、整批候选校验、导入、版本、测试与提交。操作说明见[业务默认值与手感调参](../GalaxyHaven/README.md#业务默认值与手感调参)。
- [Business.csv](../GalaxyHaven/GameData/Tuning/Business.csv) 与原生 DataTable 保存 29 项业务基线。通过注册表的 `GH_CSV` 标记区分来源。9 个绑定项目参数的个人选项移除了重复初值。服务端和本机均保留 F10 会话覆盖，显式项目保存跳过业务键，启动时跳过旧业务 INI 键并记录名称。
- 当前工作区增量编译 `GalaxyHavenEditor Win64 Development` 两次通过。导入 18 张表共 232 行，仅写入新增的 1 个资产，`data --check` 差异为 0。当前环境含尚未提交的墙材和枪械工作，已按修改块排除。对 B9 提交内容另做静态核对，29 个注册业务键与业务引用一致。未做干净副本重编、Cook 或独立 Server 构建。
- 工程检查 16 项、GameTools 68 项、游戏侧工具 5 项、调参索引 317 项通过。运行 `python3.14 Tests/verify_journey.py --quick DebugServer DebugSave Catalog CatalogLateJoin PlayerSettings --max-fps 60 --port 8736`，10 项服务端自动化和 6 轮一服双端均通过，含关闭调试重启及个人设置重载。
- 服务端忽略旧 INI 的金属价格和木板产量，两端重置金属买价回 15。晚加入端读到 18 的新报价，在途工单按开工时数值结算。两个玩家的视野 83 和 106 在重启后各自保留。证据见本机 GalaxyHaven 的 `Saved/Logs/b9-quick-01.log`、`b9-data-01.log`、`b9-data-02.log`、`b9-editor-01.log`、`b9-editor-02.log`、`b9-tools.log` 和 `b9-layout.log`。

### B8 实施记录

- GalaxyHaven 从 `a7afc48` 更新到 `ebf0042`。三名 Agent 并行负责经济与建筑、物品与武器、技能与任务等业务表。主 Agent 负责导入器、资产生成、调参测试和联机验收。按旧配置逐字段核对，42 条正式定义拆为 50 行，6 组变体的 15 条定义拆为 22 行，数值、引用和调参键一致。旧业务段和测试 TXT 已移除，测试 CSV 仅在自动化开关下加载。
- 正式表位于 [GameData](../GalaxyHaven/GameData/)。在 GalaxyHaven 根目录执行 `python3.14 Scripts/workspace.py data`，导入器用 `FTableRowBase` 行类型和 `UDataTable` 构建临时表，验证列、类型、业务 ID、材料、技能和掉落关联后更新[原生资产](../GalaxyHaven/Content/GalaxyHaven/DataTables/)。首次写入 16 个，`data --check` 只读检查通过，再次导入写入 0 个。自动化覆盖不合法表头、重复行名、整数溢出、无效的掉落引用和拒绝后原表可用。
- F10 沿用 `Config/DefaultTuning.ini`。晚加入用例将金属买价从 15 调至 18、木板产量从 1 调至 2。旧单仍产出 1 份木板。交易占用背包容量后，领取下一单被拒绝，扩容后成功领取 2 份木板。专服只公布必要数据，掉落表与明细资产设置为在客户端构建中剔除。已登记 Cook 目录，本轮未执行 Cook、打包、独立 Server 编译或全量回归。
- 使用相邻 GameTools `69db6f2`，本地改动仅本计划。`python3.14 Scripts/workspace.py build tools` 通过 68 项库测试与 5 项游戏侧测试，静态库哈希不变。工程检查 16 项、调参索引 317 项均通过。仅增量构建 `GalaxyHavenEditor Win64 Development`，首次 51 步，补充候选表拒绝测试和外观版本处理后 13 步，均通过。
- `python3.14 Tests/verify_journey.py --quick FacilityServer ItemServer SkillServer QuestServer Catalog CatalogReject CatalogLateJoin ItemVariant SkillVariant QuestVariant WallVariant FacilityVariant BlueprintMill Mill QuestTradeSkill --max-fps 60 --port 8724` 退出码为 0。4 个专服测试组执行 20 次自动化，含跨组复测。12 组一服双端通过，含 `BlueprintMill` 自动执行的已完工拆厂路径。各场种子 70435876，地形和网格 CRC 均为 `2d8891fe`。本机[验收摘要](../GalaxyHaven/Saved/Logs/b8-evidence.json)保留 40 份进程日志路径与结果。同目录 `b8-parity.log`、`b8-data-*.log`、`b8-editor-*.log`、`b8-tools.log`、`b8-layout.log`、`b8-debug-catalog.log`、`b8-quick-01.log` 留存核对记录。

### B7 实施记录

- GalaxyHaven 从 `afcc4cb` 更新到 `a7afc48`。三个 Agent 分别处理墙体、生产规则和面板及客户端测试，主 Agent 合并目录复制、工单快照、服务端校验与联机脚本。默认石墙 9001 和锯木厂 8001 沿用原有费用。普通服保留原有玩法，新增样例由验收专服追加，见[配置示例](../GalaxyHaven/README.md#增加墙体用料和生产设施)。
- 墙体变体只改加固用料，几何、支撑、碰撞和蓝图复建规则不变。两端收到目录版本 `497179731`。同墙争建 9091 时胜方石材从 2048 降至 2045，砖块从 2048 降至 2046，另一端库存不变。默认墙和变体均通过库存版本与支撑检查，变体另测伪造编号、过期报价和同号换配方。
- 每单按已有八种材料索引记录实际投入、单种产出、耗时和设施编号。开工使用扣料后的容量，调低上限时保护未结工单，领取与退款再按实际库存整单入包。专服验证多材料退款失败不部分入账、恢复容量后可重领。砖坊目录版本 `61835808`，营地拒绝 2097，建造 8091 扣 2 木材，开工扣 1 木材和 1 金属，2 秒后领 2 砖块。重复领取无收益，晚加入者只见公开设施与保护状态。默认锯木厂两条拆厂补建路径分别退 2 木材、发 1 木板。
- 使用当前相邻 GameTools `55708c0`，与锁定提交 `aa47647` 仅相差计划文档。`python3.14 Scripts/workspace.py build tools` 通过 68 项库测试和 5 项游戏侧测试，库文件哈希不变。`Tests/check_layout.py` 通过 16 项，`Tests/check_debug_catalog.py` 核对 317 项。仅增量构建 `GalaxyHavenEditor Win64 Development`，60 个步骤通过。未编译独立 Server，未做全量回归。
- 联机执行 `python3.14 Tests/verify_journey.py --quick FacilityServer WallVariant FacilityVariant WallReplace Mill BlueprintMill CatalogLateJoin Catalog CatalogReject ProductionPose --max-fps 60 --port 8714`。`BlueprintMill` 自动包含 `BlueprintMillReady`。首轮退出码为 1，只有 `CatalogLateJoin` 失败。原用例上限 2 低于默认掉落量 3，且开工前已无足够产物空间。将上限设为 3，第二单开工后交易买入 1 木板，确认满包时不丢单，扩至 4 后一次领齐。调整仅涉及该场景与验收脚本，Editor 增量 4 步通过，单独重跑 `python3.14 Tests/verify_journey.py --quick CatalogLateJoin --max-fps 60 --port 8714` 退出码为 0。
- 最终 7 项专服自动化和 10 组一服双端通过，种子 70435876，地形与网格 CRC 均为 `2d8891fe`。本机[验收摘要](../GalaxyHaven/Saved/Logs/b7-evidence.json)含 31 份进程日志路径、结算记录与结果，同目录 `b7-quick-01.log`、`b7-quick-02.log`、`b7-editor-01.log`、`b7-editor-02.log`、`b7-tools.log`、`b7-layout.log` 和 `b7-debug-catalog.log` 保留本轮输出。

### B6 实施记录

- GalaxyHaven 从 `087a3f3` 更新到 `afcc4cb`。三个 Agent 分别负责目录、怪物战斗和客户端联机用例。专服发布可接委托和怪物属性，掉落表保留在专服。默认林地清障 5001 关联训练兽 6001 和金属表 7001。沿用单人同时一单、营地同时一只训练兽的规则，已交单编号本局内不能再次领奖。野外游荡怪物保持独立，不计营地贡献，不发放营地掉落。见[配置示例](../GalaxyHaven/README.md#增加狩猎委托怪物和掉落表)。
- 在当前 UE 5.9 工作树仅增量构建 Win64 Development 的 `GalaxyHavenEditor`。首轮 UBA 45 步 58.51 秒。GameTools `d364447` 与锁定的 `aa47647` 之间只有计划文档变动，静态库内容不变。工程检查 16 项、调参索引 317 项、GameTools CTest 68 项和游戏侧 CTest 5 项全部通过。未编译独立 Server，未跑全量回归。
- 本轮在 GalaxyHaven 运行 `python3.14 Tests/verify_journey.py --quick QuestServer QuestVariant FightAndLoot QuestTradeSkill ArcheryParty --port 8704`。专服 7 项自动化和前三组双端验收通过。调参测试把已接委托从目标 2 次、奖励 125 调成 3 次、奖励 1，旧单仍按 2 次发放 125 星币，重复交单不再入账。
- 测试专服用 `-GHQuestVariantTest` 追加巡猎 5091、巡猎兽 6091 和砖块表 7091。两个客户端收到目录版本 `1422275225`，均未收到抽样表。两人同场各命中两次，每人仅产生一份待领结果。背包满时保留原材料、数量及表版本，整理后每人领取 2 份砖块、交单获得 137 星币。默认目录版本 `2094348097`，单人击败时另一名旁观者没有获得奖励。
- 首轮协作射击超时。修复测试中屏幕中心与长弓准星位置不一致、相机缓存引起的瞄准偏差，增加射界检查和未命中的快速诊断。后续命令均用 `python3.14 Tests/verify_journey.py --quick` 加用例名和 `--max-fps 60 --port 8704`。四轮日志依次为 `b6-quick-01.log` 至 `b6-quick-04.log`，退出码依次为 1、1、1、0。第二轮 `ArcheryParty ArcheryInput WildArchery` 只有骑射通过，第三轮 `ArcheryParty WildArchery` 野外射击通过，最后一轮 `ArcheryParty ArcheryInput` 两组均通过。最终两名射手共射三箭，各领奖一次。
- 汇总 7 项专服测试和 6 组一服双端，各场星球种子 70435876，地形与网格 CRC 均为 `2d8891fe`。本机 [验收摘要](../GalaxyHaven/Saved/Logs/b6-evidence.json) 保留最终通过的 19 份进程日志路径和结果。同目录保留 `b6-editor-01.log` 至 `b6-editor-04.log`、`b6-layout.log`、`b6-debug-catalog.log` 和 `b6-tools.log`。

### B5 实施记录

- GalaxyHaven 从 `22bc4e7` 更新到 `087a3f3`。专服装载技能和效果，按编号解析学习费用、体力消耗、冷却、时长和速度，发布生效值与版本。技能学习状态只同步给本人。普通配置保留疾步 3001 和 **L** 快捷键，同类技能可从 **J** 面板学习和施放。仅复用已有的疾步、体力消耗和冷却行为，见[配置示例](../GalaxyHaven/README.md#增加同类技能和效果)。
- 使用当前 UE 5.9 工作树，只增量编译 Win64 Development 的 `GalaxyHavenEditor`。GameTools 开发工作树 `c0e05b9` 相对锁定提交 `aa47647` 只有计划文档变更，构建前后静态库内容相同。工程检查 16 项、调参引用 317 项、GameTools CTest 68 项和游戏侧 CTest 5 项通过。未编译独立 Server，未跑全量回归。
- 执行 `python3.14 Tests/verify_journey.py --quick SkillServer SkillVariant QuestTradeSkill MeleeCancel --port 8694`，首轮约 98 秒，退出码 1。专服 `Skills.Catalog`、`Server.JourneyRoutes`、`Server.TrainingFight` 和后两组双端场景通过。变体用例误把到期后保留的权威帧判作再次施放。改为核对动作实例和当前动作，仅增量编译该用例后执行 `python3.14 Tests/verify_journey.py --quick SkillVariant --port 8694`，约 25 秒，退出码 0。
- 变体配置仅在测试专服启用。两端收到版本 `78062287`。操作端卖出金属获得 20 星币，学习轻步 3091 和过载步 3092 后剩 11。过载步要求 101 点体力，被拒绝且未启动冷却。轻步只扣 15 点体力，学习和施放的同号重放没有重复结算。观察端看到了位移，个人余额仍为 0。伪造编号、同号换技能、旧目录和旧生命序号均被拒绝，打断不会返还已扣消耗或清除冷却。
- 两组默认配置回归版本为 `1525872124`。三组一服双端的星球种子均为 70435876，地形和网格 CRC 均为 `2d8891fe`。本机 [验收摘要](../GalaxyHaven/Saved/Logs/b5-evidence.json) 记录各进程的日志路径和结果。同目录保留 `b5-editor-01.log` 至 `b5-editor-03.log`、`b5-quick-01.log`、`b5-quick-02.log`、`b5-layout.log`、`b5-debug-catalog.log` 和 `b5-tools.log`。

### B4 实施记录

- 在 GalaxyHaven `dd8cb4c` 基础上完成 `22bc4e7`。保留原有 23 个物品编号，分离物品和槽位、攻击配置、外观资源。新增编号 128–191 可复用剑的挥砍行为或七种非背包穿戴槽位。扩容规则和新动作类型仍需代码。配置文件需三端一致，修改后重启，见[配置示例](../GalaxyHaven/README.md#增加同类武器和穿戴装备)。
- 复用当前工作树的 UE 5.9 和 GameTools 安装产物。仅增量构建 Win64 Development 的 `GalaxyHavenEditor`，UBA 67 步用时 63.22 秒。工程检查 16 项、GameTools 68 项及游戏侧 CTest 5 项全部通过。未构建独立 Server，也未运行全量回归。
- 执行 `python3.14 Tests/verify_journey.py --quick ItemServer ItemVariant WeaponArt Hotbar CraftAndWear --port 8684`，退出码 0，用时约 145 秒。专服两项自动化和四组一服双端均通过。各场三端种子 70435876，地形和网格 CRC 均为 `2d8891fe`。
- 测试配置额外发放练习长剑 128 和练习头盔 129。错槽操作后仍以原版本完成同槽替换。专服确认 128 → 40 → 128，两端确认变体首击窗口 110–165 毫秒。旧按压松键不取消新按压，旧剑的迟到请求被拒绝，同帧换回也不会恢复旧攻击。常规配置不发放测试变体。
- 本机日志在 GalaxyHaven 的 `Saved/Logs/`，见 `b4-editor-02.log`、`b4-quick-01.log`、`b4-evidence.json`、`b4-layout.log` 和 `b4-tools.log`。

### 首批实施记录

- 开工时两库工作树干净。GameTools 为 `ede67839f06361784130748dbe4a7b7bd03862b0`，GalaxyHaven 为 `ed6ade25632bbd70d1e7486cefc042684c97865c`。先以原程序完成 `TransactionReplay`、`CraftAndWear`、`MeleeInput`。工单交错风险来自旧代码的全局日志检查，旧程序没有专门复现场景。
- A 负责服务端私有处理器和交错测试。M 从 `Decide` 调用 `Route`、`Execute` 或 `Plan`，由 `Commit` 一次提交。余额、委托、掉落和设施分别记录最近变更的日志修订号。订单按编号、阶段和工位复核。旧请求不能在失去地基后自动改到营地结算。松键只消费匹配按压。
- B 负责装载、试算和面板。M 接入 `SendDefinition`、请求与回执、服务端目录和公开报价同步。普通服测试让两端保留本地默认配置，专服独自指定金属买价 19、基础工单产量 3 和两条测试数据。实际面板买入与批量加工后，买方 13 星币、3 木板，旁观者仍为 0。晚加入测试核对调价、旧单产 1、新单产 2、容量不足拒绝和扩容重领。新增方法见 [营地配置说明](../GalaxyHaven/README.md#增加营地商品和配方)。
- C 负责依赖安装检查和消费测试。从声明的远端新克隆仅见 `origin/main` 指向 `f1b69f810182b167e062e6b248ba282f1568210b`。该版库测试 41/41，但游戏侧报出 12 个缺失头文件并退出 1。用新头文件配旧库也能捕获四个未解析符号。候选 `aa476471edc40c4c048dde6eedc62ffd9b928db9` 与远端相差 10 个提交，干净本地副本及临时匹配锁通过 68 + 5 项。见 `build/framework-c-{old,gh}/local-final.log` 和 `build/framework-c-badlink/link.log`。未推送、未改正式锁，待发布后按第 6 节从远端重新克隆并完成正式锁定构建。
- 性能检查限于服务端事务层源代码。原版与本版成功松键、开工、交易各自显式复制整包的次数均为 0、1、1。接取、交单和学习从 1 降至 0。未统计库存内部算法的临时数据。旧基线没有逐请求耗时埋点，同时编译时系统出现内存限流，未据此推断延迟或吞吐收益。
- M 以 GalaxyHaven 提交 `82e17ad54fff24522a67583113c6656887f505ce` 验收。工具链为 Windows x64、VS 2022 工具集 14.44.35207、UE 5.9 源码版。开发模式使用平级 GameTools，UE 链接 `BuildArtifacts/GameTools/Win64/lib/GameTools.lib`。工程检查 14 项、调参隔离和回放各 7 项、317 个参数的静态引用、库测试 68 项、游戏侧 CTest 5 项及四个 Development 目标均通过。
- 最终源码按第 7 节运行 27 组用例及 3 组延迟复测，退出码均为 0。专服 3 组完成 17 次自动化测试。其余 24 组中，BlueprintMill 与 DebugReplay 各起两次会话，连同延迟复测共 29 次一服双端。每场的三端地表种子均为 70435876，地形与网格 CRC 均为 `2d8891fe`。修复过观察者未就绪和旧交易字段污染重复打开的问题，重复打开现验证每人 32 次成功且版本不变。
- 本机证据在 GalaxyHaven 的 `Saved/Logs/`，包括 `framework-baseline.log`、`framework-all-final.log`、`framework-primary.log`、`framework-regression.log`、`framework-delay.log` 与 `framework-evidence.json`。最后一个文件索引每组的专服与客户端原始日志。测试使用编辑器专服和两个独立的离屏客户端，端口依次为 8464、8466、8465。80 ± 20 毫秒为各端模拟发包延迟。统一构建后又在端口 8467 复测 Server、JourneyIsolation、Catalog、TransactionReplay，全部通过，见 `framework-smoke.log`，这四组未重复计入上述统计。日志和临时配置没有入库。
