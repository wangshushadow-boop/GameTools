# 技能资格

[GameTools](../../README.md) · [公开接口](include/gametools/skill/eligibility.hpp) · [测试](tests/eligibility_test.cpp) · [示例](../../examples/skill_eligibility.cpp)

已实现 S1。链接 `GameTools::Skill` 或聚合库。所有数量非负，非法参数优先拒绝。`check_learn` 依次检查是否已学、前置和余额。成功时返回应扣款，单位为最小货币单位。`check_cast` 依次检查未学、禁用、剩余冷却和可用资源。仅在冷却中返回非零的剩余毫秒值，冷却正好归零、资源恰好足够即可施放。

两个函数只读快照，常量时间且无堆分配。拒绝时开销为零。实际的授予、扣款、资源消耗和冷却生命周期均由游戏提交，不能与引擎重复扣费。
