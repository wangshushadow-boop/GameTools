# 动作

[GameTools](../../README.md) · [公开接口](include/gametools/action/action.hpp) · [示例](../../examples/action.cpp) · [单测](tests/action_test.cpp) · [计时](../../tests/verification/benchmarks/action.cpp)

链接 `GameTools::Action`。动画、物理、状态复制、输入采样、消耗、冷却和伤害由游戏处理。全部入口均为 `noexcept`，无全局状态和堆分配。

[分步动作时限](include/gametools/action/progress.hpp)由调用方给出初始截止值。`advance` 只接受递增步骤或首次完成，回执到期后失效。所有时刻与窗口使用同一单调时钟和单位。

## 交互目标选择

游戏筛选候选目标，逐项将可执行性和距离平方传给 [`prefer_interaction`](include/gametools/action/interaction.hpp)。首项比较时传 `std::nullopt`。返回 `true` 时用候选替换当前项。可执行项优先，同类选较近者，等距保留先到者。负数或非有限距离无效。若所有目标都不可执行，游戏仍能用最近一项解释原因。执行前由游戏重新校验权限和目标状态。

## 连招与蓄力

[连招接口](include/gametools/action/combo.hpp) 中，`plan_combo` 返回最早出招时间和当前可打出的段数。`has_window` 表示本段仍有接招窗口，包含开放前的等待时间。只有实际出招落在左闭右开的窗口内，`next_step` 才会递增。

提前松手用 `expires_at` 算缓存截止时间，同时保留原始按下时刻和松手时的按压时长。执行时重新判段，`charge_stage` 和 `charged_power` 不计排队时间。见[边界用例](tests/combo_test.cpp)。

## P0 · 动作准入与互斥

角色持有 1 至 64 个零初始化的动作组。每组保留一个时间线和一个待处理输入。单动作角色可使用 `Slot slots[1]{}`。组号从零开始，动作编号 0 保留给空闲。时间参数为同一仿真时间轴上的整数毫秒。

- `exclude(slots, a, b)` 在两个组之间建立双向互斥。传入 `false` 解除。自指、越界、会使两个已有动作冲突的设置被拒绝。
- `decide` 只查询。外部 `tags` 与所有尚未结束的 `granted` 合并后，必须包含 `required` 的所有位且不能包含任一 `blocked` 位。要求和禁止有交集时，动作定义无效。
- 其他互斥组占用时拒绝跨组打断。目标组空闲时可开始。同组只有优先级严格更高的新输入，才能在旧动作的取消窗口中打断。`category` 是新动作的类别掩码。`Window{begin_ms, end_ms, mask}` 使用左闭右开区间，重叠窗口按位或合并，负起点及空窗口忽略。
- `start` 复用同一判断，成功会写入新实例并增加本组序号。`Decision::accepted()` 包括开始与打断。打断时直接替换旧实例，调用方若需要旧实例做清理，应在开始前保存。拒绝保持所有槽不变。

## P1 · 时间线和输入缓存

`advance` 按非负步长推进相对时间。空闲组返回 `Idle`。有动作时，暂停、零步长或已完成均返回 `Success` 且不改进度。中间步返回 `Advanced`，第一次到达终点返回 `Completed`。过大的步长止于终点。临时授权此时失效，组仍占用，以便调用方结算最后一步。`finish` 只结束已完成动作，`cancel` 可提前结束。两个入口都保留序号和缓存。`reset` 额外清空所有缓存，保留序号与互斥关系。序号达到 `UINT32_MAX` 时不能再启动新实例。

| 查询模式 | 标签不足或被禁止 | 同组占用或互斥组冲突 |
| --- | --- | --- |
| `Never` | 拒绝 | 拒绝 |
| `OnConflict` | 拒绝 | 建议缓存 |
| `WhenBlocked` | 建议缓存 | 建议缓存 |

仅在动作无法立即开始或打断时考虑缓存。`Buffered` 表示建议缓存。调用方显式执行 `offer(slots, group, {id, priority, expires_ms, payload}, now_ms)` 提交。`payload` 可保存调用方记录的目标编号或输入序号。过期时间使用绝对毫秒值，构造时由调用方检查加法溢出。

未过期的旧输入只能被更高优先级替换，同优先级保留先到者。`peek` 查询，`take` 取出并清空。两者在 `now_ms >= expires_ms` 时返回 `Expired` 且不修改槽位，新到有效输入可直接覆盖过期记录。游戏在执行缓存前应重新核对最新目标、资源、标签和准入条件。

## P2 · 快照与回退

`capture` 和 `restore` 接收两份等长、互不重叠的数组。快照包含所有组的时间线、输入缓存和互斥掩码。恢复前要求互斥配置与目标一致。校验时间、实例序号、空闲状态、输入有效性及组间冲突后才整批写入。失败保留原数组。操作单组时间线或输入时，调用方应提供通过校验的组表。

`rewind(slots, group, point)` 由调用方保证回退点来自同一角色、同组、同一动作实例。从该角色的快照取点时使用 `snapshot[group].active`。`Timeline` 不记录角色和组号，各组独立计序，即使所有字段相同也无法判断来源。

目标组越界、组数非法、时间线格式错误或回退点为空闲状态时返回 `InvalidInput`。回退点的 `id`、`serial`、`priority`、`duration_ms`、`granted` 必须与当前动作一致，`elapsed_ms` 不能大于当前进度，否则返回 `Mismatch`。拒绝时所有槽不变。成功只写目标组的 `elapsed_ms`，已消费输入不会恢复。

全量 `restore` 可能使旧序号和缓存重新出现，调用方还需管理仿真时间、预测请求和已经提交的业务效果，避免重复扣费或发奖。

## 验证

在仓库根目录运行 `cmake -DONLY=Action -P build.cmake`。单测覆盖互斥对称性、并发授权、打断边界、缓存过期、终点重复推进、最大步长、序号耗尽、快照拒绝与状态不变。测量方法和本机结果见[安装包对照与计时](../../tests/verification/README.md)。

已在 Win64 的 MSVC 19.38 和 WSL Ubuntu 24.04 的 GCC 13.3 上通过 Release 单模块及全量构建、CTest、安装和外部示例。游戏内网络同步及预测效果需在调用方单独验证。
