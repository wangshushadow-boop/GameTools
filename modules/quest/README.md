# 任务

[GameTools](../../README.md) · [接口](include/gametools/quest/progress.hpp) · [单测](tests/progress_test.cpp) · [示例](../../examples/quest_progress.cpp)

链接 `GameTools::Quest`。`advance` 以一个正整数目标和一条已确认事件计算下一状态。一份委托按 `Available → Active → Ready → Claimed` 推进。接单和交单事件增量为零，进度事件增量为正。

- 未接单时进度为零。接单后累加进度并封顶，仅首次达标返回 `became_ready`。达标或交付后再收到进度，成功返回原状态。
- 只有待交付状态可申请交单。`claim_requested` 表示本次产生发奖意图，需由游戏将领取结果与新状态一并提交。失败时保留原来的待交付状态。
- 拒绝重复接单、提前或重复交付、非法计数和未知状态。拒绝时不改变进度，不产生交付或达标事件。

## 已确认操作去重

游戏先校验参与者和任务目标，再用 `credit_once(target, state, last_operation, operation, delta)` 计算进度。只接受已接单且未达标的有效状态。编号为正，数量为正，重复和更早的编号返回 `Duplicate`。成功时将 `next` 和本次操作编号一起保存，拒绝时两者都不变。

该接口适用于同一来源按递增顺序交付的通知，编号可以跳过但不能回绕。接单时记下已确认的最新编号，跨会话恢复时保留该编号。不同来源单独计序，乱序通知须先由调用方排序。单次转换为常数时间，无堆分配。材料扣除与奖励发放由游戏负责。
