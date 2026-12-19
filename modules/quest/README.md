# 任务

[GameTools](../../README.md) · [接口](include/gametools/quest/progress.hpp) · [单测](tests/progress_test.cpp) · [示例](../../examples/quest_progress.cpp)

链接 `GameTools::Quest`。`advance` 以一个正整数目标和一条已确认事件计算下一状态。一份委托按 `Available → Active → Ready → Claimed` 推进。接单和交单事件增量为零，进度事件增量为正。

- 未接单时进度为零。接单后累加进度并封顶，仅首次达标返回 `became_ready`。达标或交付后再收到进度，成功返回原状态。
- 只有待交付状态可申请交单。`claim_requested` 表示本次产生发奖意图，需由游戏将领取结果与新状态一并提交。失败时保留原来的待交付状态。
- 拒绝重复接单、提前或重复交付、非法计数和未知状态。拒绝时不改变进度，不产生交付或达标事件。

单次转换为常数时间，无堆分配。任务实例、参与资格、事件去重、材料扣除和奖励发放由游戏负责。
