# 组件的存储与生命周期

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 加一个标签会发生什么

[ecs_component_init](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L1198)注册组件类型，[类型钩子](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/type_info.c#L412)描述构造、复制、移动和销毁。常规表存储按实体拥有的标识组合组织数据。添加标签即使没有新增数据列，也可能改变这个组合。

以一台刚开工的机器为例。原表含位置和工单，开工时添加“运行中”标签。若由此换表，[flecs_commit](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L210)进入[实体搬移](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L151)，为目标表追加行、[迁移组件](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/storage/table.c#L1780)，随后删除旧行。此处描述常规表路径，不能把它推广到所有稀疏组件或特殊存储。

**接口影响**　把表列指针当作本次访问内的借用。跨结构变化、延迟命令合并或世界重建时，保留完整实体标识并重新获取数据。异步任务取值快照，返回结果后再由拥有状态的一方写回。

## 怎样拆分业务状态

| 变化方式 | 建议表达 | 观察指标 |
| --- | --- | --- |
| 每步变化的剩余工作量 | 普通数值字段 | 每步读取量、写入量 |
| 相对稳定的机器类别 | 标签、关系或配置键 | 匹配表数量与遍历成本 |
| 高频开关 | 对照字段判断与标签增删 | 搬移次数、批量扫描耗时 |
| 大型库存或外部资源 | 由已有模块持有，组件引用稳定键 | 查找开销、资源释放次数和失效引用 |

无需将所有字段拆成独立组件。共享模板保持只读，可变工单按实例持有。通过可写引用改值时若需要通知，应遵循 [ecs_modified_id](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L1870) 等接口的约定，普通内存写入不自带完整的业务变更记录。

## 上游测试与验收

[移除时析构](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/core/src/ComponentLifecycle.c#L287)、[删除时析构](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/core/src/ComponentLifecycle.c#L311)和[加标签时移动](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/core/src/ComponentLifecycle.c#L484)适合对照资源生命周期。建议反复给同一台机器添加、移除标签，检查工单值仍一致、外部资源只释放一次。再比较稳定遍历与频繁增删两组负载。
