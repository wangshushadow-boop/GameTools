# 系统注册与单次执行

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 谁负责运行一次系统

[ecs_system_init](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L292)将查询描述、动作和上下文组织成系统。调用方可使用 [C++ 手动执行入口](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/include/flecs/addons/cpp/mixins/system/impl.hpp#L58)，底层通过 [ecs_run](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L219)进入 `ecs_run_worker`。这条路径适合把单个系统嵌入已有的业务步骤。

| 位置 | 源码中的行为 | 调用方需要理解的边界 |
| --- | --- | --- |
| [单次执行](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L195) | 根据传入的世界或阶段决定是否由当前层开启与结束命令范围 | 外层已经处于延迟状态时，不要假定函数返回后所有结构变更都已可见 |
| [触发来源](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L34) | 可以根据 tick 来源决定本次是否执行 | 手动调用次数不能直接等同于实际完成次数 |
| [查询迭代](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L81) | 根据查询、分组与执行方式选择遍历路径 | 一次系统调用可能产生多个批次，也可能没有匹配项 |
| [上下文清理](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/system/system.c#L229) | 销毁时按配置释放上下文 | 明确哪些对象由系统拥有，避免外部再次释放 |

## 加工实例

业务先算出本步有效工作量。系统按批读取机器状态，只给未暂停且有能源的工单扣除剩余量。到达零时写入待领取状态并记录工单编号。本轮结束后业务汇总真实变化，再保存或通知。若采用多线程，每个工作任务先收集自己的结果，合并时按业务顺序处理冲突。

工单 O7 剩余 3 秒，传入 5 秒时只完成 O7 一次。若产物已满，下一次调用仍保持待领取。是否将多出的 2 秒用于新工单必须由业务明确允许。回调里直接写数据库或向玩家发奖会让重演、重试和异步合并变得困难。

## 上游用例与替代路径

对照[手动执行一个组件查询](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/SystemManual.c#L38)和[无匹配项](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/addons/src/SystemManual.c#L95)。增加空世界、无电、暂停、超时长、工单已完成五类样本。若只需给少量工单做一次计算，直接调用[生产规则](../../../gameplay/economy/production/README.md)即可，不要求注册系统。
