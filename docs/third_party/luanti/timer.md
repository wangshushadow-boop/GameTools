# 节点计时器与离线生产

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 到期队列如何工作

[NodeTimerList 的成员](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.h#L102)包含按触发时间排序的多重映射、按位置查找迭代器的索引、当前时间和最近触发时间。多个位置可以同时到期。[set](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.h#L88)会先移除该位置的旧记录，再插入新记录。需要同一位置多个独立任务时，项目还要把任务标识纳入键。

[step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/nodetimer.cpp#L112)累加时长。没有计时器或还没到最近触发时间时直接返回。到期后按时间取出记录，补入超出的时长，维护位置索引并更新下一次触发时间。计时器数量为 n 时，有序映射的常规插入与按键查找为对数级。大量任务集中到期时，回调和索引移除仍有实际成本。

[MapBlock::step](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L174)先取回本次到期列表，再调用位置对应的回调。回调要求重复时，以原超时、已过时间 0 重新安排。回调也可能使块失效，不能假定后续位置仍可访问。

## 12 秒究竟能生产几块木板

设加工周期为 5 秒，工单刚开始。一次推进 12 秒，原计时器只出现在这批到期记录中一次，回调可读取实际经过的 12 秒。是否得到两份产物取决于工单规则。

| 游戏条件 | 建议结算 | 恢复时保留什么 |
| --- | --- | --- |
| 只排了一个工单 | 完成 1 份，等待领取 | 工单号与实际产物，不自动再开工 |
| 连续生产，材料、能源和容量充足 | 完成 2 份，下一周期累计 2 秒 | 已扣材料、产量、下期进度、已结算时点 |
| 连续生产，5 秒后断电 | 只有前 5 秒有效，完成 1 份 | 停电区间与停机状态 |
| 等待领取时出口已满 | 保留产物，按游戏规则暂停 | 领取状态与数量，恢复时不重抽 |

[区域激活](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L555)根据块时间戳和[游戏时间](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L874)算差值，之后[推进节点计时器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L581)。这不足以推导服务停机期间也有产能。离线补算需要由游戏明确时间来源、上限、暂停条件和已结算时点。

## 复用与验收

建议将按键替换、取消和到期枚举作为 [Core 时间模块](../../../core/foundation/time/README.md)的候选行为。[生产模块](../../../gameplay/economy/production/README.md)只接收有效工作量。同一个工单不能既从地图回调扣时，又由 [Flecs 流水线](../flecs/pipeline.md)再扣一次。

测试同键重设、空队列、相同到期时刻、超大步长、回调删除对象、卸载重载和同一时点重复恢复。比较一次推进 12 秒和分段推进的最终产量。需要等价的是相同业务规则下的产量，回调次数可能不同。
