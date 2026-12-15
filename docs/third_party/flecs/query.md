# 查询、缓存与变化检测

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 从查询描述到批次

[ecs_query_init](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/query/api.c#L461)接收筛选描述，将匹配规则交给查询实现。[ecs_query_iter](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/query/engine/eval_iter.c#L1032)创建一次遍历的迭代器，[ecs_query_next](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/query/engine/eval_iter.c#L466)推进结果。查询对象表达要找什么，迭代器记录这一次遍历到了哪里。

例子是找出有生产进度和能源数据、未暂停的机器。调用方只读能源，修改剩余工作量。某批中的机器可以共用一个配方来源，但工单进度各自独立。固定来源或共享字段不能一概按每个实体一份连续值读取，应当按字段来源选取数据。

## 何时启用缓存

| 用法 | 建议 | 原因 |
| --- | --- | --- |
| 每步遍历同一批数据 | 试用缓存查询，复用查询对象 | 将匹配维护成本与重复求值成本进行比较 |
| 调试界面临时查一次 | 先用简单查询 | 短命查询可能无法摊薄准备成本 |
| 空闲区域跳过整批计算 | 对能缓存的部分评估变化检测 | 仅当输入没变化就无需执行时才安全 |
| 在线倒计时 | 保留时间输入或设置唤醒点 | 组件不变时，经过时间仍可能改变业务结果 |

[ecs_query_changed](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/query/cache/change_detection.c#L626)要求缓存查询。实现先检查固定来源的监视信息，再检查缓存。不能缓存且没有固定来源的条件无法仅靠该机制完整追踪。变更信号可提示重新处理某批数据，无法给出每个收件人该收到哪些业务事件。

**反例**　同表 100 台机器只有一台刚完成。即使检测到该表变化，也应根据实际完成的工单生成一条结果，由业务决定谁能领取。不能向 100 台机器的所有者都发奖。

## 验收

参考[写值后检测](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/query/src/ChangeDetection.c#L135)、[跳过写入批次](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/query/src/ChangeDetection.c#L505)与[固定来源](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/query/src/ChangeDetection.c#L1046)。分别运行全量扫描和变化筛选，交替插入、删除、暂停并更换配方。按工单编号比较结果集，避免依赖遍历顺序。记录维护缓存、查询和下游处理的总耗时。
