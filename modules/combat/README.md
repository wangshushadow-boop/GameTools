# 战斗

[GameTools](../../README.md) · [调参和回放](../../examples/README.md#战斗调参和回放) · [独立对照](../../tests/verification/checks/combat.cpp) · [计时](../../tests/verification/README.md#角色战斗)

链接 `GameTools::Combat` 或聚合库，使用命名空间 `gametools::combat`。所有入口均为 `noexcept`，无全局状态和堆分配。`Magazine::use` 开火和 `finish_reload` 完成装填会原地更新弹匣，预览时请使用副本。权威方核对版本后提交一次。命中检测、实时属性、配置加载、动画、冷却、计时和网络由游戏管理。

| 入口 | 适用范围 | 测试 |
|---|---|---|
| [resolve_strike](include/gametools/combat/strike.hpp) | 单分量或混合伤害、固定穿透、整击格挡和吸盾，按分量数线性计算 | [strike](tests/strike_test.cpp) |
| [resolve_heal](include/gametools/combat/heal.hpp) | 治疗封顶，常量时间 | [heal](tests/heal_test.cpp) |
| [collect_hit_slices](include/gametools/combat/hit_window.hpp) | 按动作进度求本步有效攻击时段，按窗口数线性计算 | [hit_window](tests/hit_window_test.cpp) |
| [ticks_before](include/gametools/combat/periodic.hpp) | 常量时间计算周期效果的到期次数、首跳和下一跳时刻 | [periodic](tests/periodic_test.cpp) |
| [qualifies_for_credit](include/gametools/combat/contribution.hpp) | 常量时间核对贡献者的生命代次、时限和距离 | [contribution](tests/contribution_test.cpp) |
| [prefer_target](include/gametools/combat/target.hpp) | 对已筛选的目标按优先级、距离平方与稳定编号逐项择优。非有限或负距离无效，同分保留原目标 | [target](tests/target_test.cpp) |
| [resolve_contact](include/gametools/combat/contact.hpp) | 加入防御与韧性判定，内部只调用一次 `resolve_strike` | [contact](tests/contact_test.cpp) |
| [Magazine](include/gametools/combat/magazine.hpp) | `can_reload` 判断有缺口且有备弹，`auto_reload` 额外要求空匣。`use` 开火或开始换弹，完成换弹时用最新快照调用 `finish_reload` 扣备弹 | [magazine](tests/magazine_test.cpp) |
| [Draw](include/gametools/combat/draw.hpp) | 按蓄力时长和最短比例计算进度、可松弦时刻与威力。最短阶段只给基础威力，之后线性增加额外威力 | [draw](tests/draw_test.cpp) |

## 使用示例

```cpp
#include <gametools/combat/contact.hpp>

using namespace gametools::combat;
const DamagePart parts[]{{100, 20, 5, 2500}, {10}};
const Strike strike{parts, true, 15000};
const Vitals before{60, 30};
const Defense defender{.in_arc = true, .blocking = true, .stamina = 10, .poise = 6};
const Impact impact{.blockable = true, .block_cost = 10, .block_bp = 5000, .poise_damage = 6};
const auto result = resolve_contact(strike, before, defender, impact);
// 先判断 result.hit.status。此处格挡成功，吸盾 30、扣血 25，剩余体力 0。
```

结果包含终值与差量。更新生命时选择写入 `after.hp` 或扣除 `applied`，两者只能用一次。接入防御后，直接使用 `ContactResult::hit`，不要再结算一次普通攻击。

## 参数和取整

生命、盾、攻击、防御、穿透、治疗、体力、成本和韧性值均为非负 32 位有符号整数。`full_bp` 表示一倍，等于 10000 基点。抗性和格挡减免在 [0, 10000]，暴击倍率在 [10000, 100000]。未暴击时仍校验倍率。负值、越界和非法末项均拒绝整击。检查 `HitStatus`，拒绝时差量和事件为零，原始状态逐字段返回。

1. 游戏按自身伤害类型准备 1 至 `max_damage_parts`（16）项。对同一防御口径的攻击来源先用宽整数归并，每次相加如超出 INT32_MAX 就拒绝。全击共享暴击判定。无视防御和抗性可传零防零抗。分量表由调用方持有，`Strike::parts` 只在调用期间借用。
2. 各项先以固定穿透抵消防御，再从攻击中扣除有效防御，两步结果最低均为零。暴击时乘倍率向下取整，再乘抗性后的比例向下取整。
3. 用 64 位整数累加每项理论值，再乘剩余格挡比例并取整得到 `damage`。上例两项为 95 和 15，合计 110，格挡一半后为 55。活着时先按盾限幅得到 `absorbed`，余量再按生命限幅得到 `applied`。只有从正值降为零才报告 `shield_broken_now`、`downed_now`。已倒地时保留理论伤害，不扣血或盾。
4. 治疗要求 `max_hp > 0` 且 `hp <= max_hp`。先按缺失生命限制恢复量再相加。满血、零治疗和倒地时成功但恢复零。回盾与复活由游戏处理。

## 防御和受击

`Defense` 是接触时的目标快照。`Impact` 控制这次攻击能否招架、能否格挡、格挡成本与减免、削韧量。先检查所有数值，包含此次不会用到的字段。成功后按表从上往下取首个匹配项。

| 条件 | outcome | 资源变化 |
|---|---|---|
| 已倒地 | Inactive | 无 |
| 本击闪避生效 | Evaded | 无 |
| 正面、招架中且可招架 | Parried | 无，攻击者的反应由游戏处理 |
| 正面、格挡中且可格挡，体力够用 | Blocked | 扣格挡成本，按格挡减免计算伤害，不削韧 |
| 满足格挡条件但体力不足 | GuardBroken | 清空体力，无格挡减免，扣韧性 |
| 其他 | Hit | 无格挡减免，扣韧性 |

只有韧性从正值降为零时才返回 `poise_broken_now`。冲击量独立于实际扣血，护盾吸收不阻止削韧。无冲击的攻击传零。新倒地优先返回 `Reaction::Down`，其次是破防或本次失衡的 `Stagger`，其他情况为 `None`。硬直时间、霸体和回韧由调用方决定。

## 周期效果

`ticks_before(start_ms, end_ms, interval_ms, next_ms, before_ms)` 使用同一时间轴的非负整数毫秒。起点早于终点，间隔为正，待处理跳点 `next_ms` 须晚于起点。只统计 `[start_ms, end_ms)` 内严格早于 `before_ms` 的跳点。游戏可先处理此前的跳伤，再处理同一毫秒的到期、刷新和跳伤。

例如 `ticks_before(0, 2500, 1000, 1000, 3000)` 返回 1000 和 2000 毫秒两跳，下一跳仍为 3000。即使待处理跳点已达到或越过终点，输入仍合法。无到期跳时 `count` 为零，`first_ms` 与 `next_ms` 保留输入的待处理跳点。非法输入或下一跳溢出时同样不推进，并返回 `valid == false`。游戏负责叠层、计时和逐跳提交，目标失效时停止。

## 贡献资格

`qualifies_for_credit` 要求命中时和结算时的生命代次相同且为正。结算时刻和截止时刻取同一时间轴的秒数。距离平方与奖励半径平方用相同单位，恰好在半径上仍有效。以上四个量须为非负有限数。非法输入返回 `false`，不更改快照。

例如 `qualifies_for_credit({3, 3, 15., 15., 25., 25., Deadline::Inclusive})` 在截止时刻仍有效。改用 `Deadline::Exclusive` 时已过期。只清理过期贡献时可将两个距离平方都设为零，等结算时再读取现场距离。若同一命中记录还包含不受该时限约束的资格，可单独用 `Contribution::same_life()` 核对正生命代次。游戏决定是否在场、任务归属、是否授奖和如何去重。

## 时间线与调参

从 [Action](../action/README.md) 推进前后的相对毫秒构造 `[from_ms,to_ms)`，满足 `0 <= from_ms <= to_ms <= duration_ms`，总时长为正。有效段表可空，最多 UINT32_MAX 项，按开始时间升序。每段是动作范围内的非空左闭右开区间，允许首尾相接，不能重叠。取消窗控制能否打断，攻击有效段控制何时需要检测接触。

`collect_hit_slices` 先检查整表，再写入交集及原段号。输入输出不得重叠。非法结果为 `InvalidInput` 且数量为零，空间不足返回 `BufferTooSmall` 和所需数量，两者均不写缓冲区。零步长不产生切片。完成帧先处理最后的切片再 `finish`。步内切换动作时，在切换点拆步。

游戏按切片检测目标，对同一攻击实例、段号和目标生命代次只结算首次有效接触。防住或闪避也消耗这一段机会。下一段使用最新状态。版本失效、非法输入和提交失败不记命中。网络请求回执、预测快照、攻击实例及奖励记录各自管理。

调试工具可直接绑定下列输入和输出。游戏保存参数版本和分量数组，在招式启动时固定该次使用的参数。回放时保留接触时间、目标代次和当时的防御快照，避免读取修改后的配置。

| 要调的内容 | 调用侧输入 | 观察结果 |
|---|---|---|
| 出手、连段间隔、取消和输入缓冲 | 动作时长、`HitWindow`、`action::Window`、输入过期时间 | 原段号、裁剪区间、打断和缓存决策 |
| 伤害曲线与吸盾 | `DamagePart`、`Strike`、`Vitals` | 理论伤害、吸收、扣血、破盾及倒地 |
| 招架时长、方向、体力及削韧 | 调用方按时间和方向生成 `Defense`，传入 `Impact` | 防御结果、体力和韧性余量、失衡与主反应 |
| 持续伤害、叠层与回复 | 用 `ticks_before` 计算跳点，逐跳调用伤害或治疗 | 实际扣血、恢复、触发次数 |

运行 `cmake -DONLY=Combat -P build.cmake` 验证单模块。[安装包示例](../../examples/README.md#战斗调参和回放)包含命令行预览、双目标回放和周期效果。
