# Flecs 的构建边界与世界生命周期

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 从构建目标到运行实例

[上游工程](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/CMakeLists.txt#L4)以 C 编译核心实现，C++ 侧通过头文件使用接口。从源码集成时，构建环境还要能编译 C。已有 C++ 编译配置不能单独证明这个条件成立。

| 位置 | 本次提交的行为 | 对调用方的影响 |
| --- | --- | --- |
| [CMake 选项](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/CMakeLists.txt#L6)与[目标生成](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/CMakeLists.txt#L70) | 静态、共享库默认都启用，测试默认关闭。静态目标公开传递 flecs_STATIC 定义 | 只用静态库时可在集成处关闭共享构建，链接 `flecs::flecs_static`。不手动复制上游宏 |
| [功能开关](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/include/flecs.h#L193) | 默认提供 C++ API、系统和流水线等，可经自定义构建裁剪 | 第一次先用默认组合。裁剪时库和调用方保持一致，确认所选示例仍能构建 |
| [世界初始化](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/world.c#L880) | `ecs_mini` 创建基本世界，[ecs_init](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/world.c#L967) 在此基础上导入启用的内置功能 | 需要系统与流水线时先用标准初始化，避免把单纯减少初始化工作当作免费裁剪 |
| [世界结束](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/world.c#L1080) | `ecs_fini` 进入世界的清理过程 | 外部工作、借用对象、回调上下文必须有清晰的结束顺序 |

## 为什么不需要再包一套世界接口

[C++ 的 progress](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/include/flecs/addons/cpp/mixins/pipeline/impl.hpp#L48)进入 C 层的 [ecs_progress](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/addons/pipeline/pipeline.c#L770)。后者同时处理帧开始、首次启动、工作线程与帧结束。已有主循环的游戏可以保留控制权，只在需要时调用它。

一个游戏进程可以持有多个世界。一个世界也能容纳多个区域。选择依据是状态能否独立暂停、卸载和更新。仅仅拥有不同的区域编号，无需为每个区块创建一整套世界和调度资源。

## 接入次序与验证

1. 只在需要批量模拟的程序目标引入 Flecs。创建世界，注册组件与业务系统，最后恢复存档中的实体。
2. 只读配置可由多个世界共用。世界指针、查询、实体映射和订阅随各自实例创建与销毁。异步结果必须指明原实例。
3. 关闭时停止外部写入，收回工作任务，处理未提交结果，释放引用该世界的外部对象，最后销毁世界。

**验收**　在 A、B 两个世界中分别注册相同的工单类型。只推进 A，再销毁 A。B 的进度不应改变。重新创建 A 后，原有任务返回时不能写进新 A。若切换成直接调用普通对象，同一份生产规则仍应独立构建。
