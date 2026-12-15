# 流水线、时间与延迟写入

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 一次 progress 做了什么

[C++ 入口](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/include/flecs/addons/cpp/mixins/pipeline/impl.hpp#L48)调用 [ecs_progress](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/pipeline/pipeline.c#L770)。它开始一帧，第一帧运行启动系统，按需处理工作线程，运行当前流水线，最后结束一帧。只想执行一个系统时可走[手动路线](system.md)。

**传入 0 不能表达暂停。** [ecs_frame_begin](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/frame.c#L112)在用户时长为零时采用测量得到的时间，再根据时间倍率计算本步时长。如果整个业务世界暂停，可以不推进该世界。如果只暂停工厂，则在生产规则中检查暂停条件。保持网络心跳运行并不要求工单同时推进。

## 为什么系统顺序仍不足以说明可见性

[流水线构建](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/pipeline/pipeline.c#L286)根据系统查询项、执行方式等划分操作段。[依赖检查](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/pipeline/pipeline.c#L179)区分已经可见的数据和等待写入的阶段命令。进入和退出[只读阶段](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/stage.c#L293)是理解结构变化可见时机的另一处入口。

| 场景 | 判断依据 | 建议用例 |
| --- | --- | --- |
| A 修改正在遍历的普通数值，B 读取 | 写入现有列与新增组件走不同路径 | 检查 B 看到的数值，避免每次写值都强制合并 |
| A 延迟添加“就绪”，B 查询“就绪” | 调度器需要从声明中获知这一写入 | 声明结构写入及读取关系，验证同一步或约定的下一步可见 |
| A 写外部仓库，B 决定谁能领取 | 外部数据库与自有容器的冲突没有完整表达在 ECS 查询里 | 由业务按稳定顺序裁决，确认后才发放 |
| 同一步手动调用生产系统又让流水线调度它 | 两次调用均可能产生业务效果 | 同一系统只保留一个执行来源，比较剩余时长 |

## 验证依据

[阶段顺序](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/Pipeline.c#L135)、[阶段写入后合并](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/Pipeline.c#L465)与[主存写入的对照](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/Pipeline.c#L523)应一起读。另见[自动时间用例](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/core/src/World.c#L1652)和[工作线程时长](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/MultiThread.c#L1413)。

项目验收可记录每步输入、实际系统调用次数、合并后的就绪对象和最终产量。把单线程和多线程结果按业务编号排序后比较，不能把线程完成先后当成领取顺序。
