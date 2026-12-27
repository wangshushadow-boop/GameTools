# 技能资格

[GameTools](../../README.md) · [公开接口](include/gametools/skill/eligibility.hpp) · [测试](tests/eligibility_test.cpp) · [示例](../../examples/skill_eligibility.cpp)

链接 `GameTools::Skill` 或聚合库。`check_learn(known, prerequisites_met, price)` 依次检查学费非负、尚未学习、满足前置条件。返回 `LearnStatus::Success` 后，用 [Economy](../economy/README.md) 的 `plan_balance(balance, -price)` 检查余额。授予成功后再提交新余额。

`check_cast` 依次检查参数、是否已学、禁用、剩余冷却和可用资源。仅在冷却中返回非零的剩余毫秒值，冷却正好归零、资源恰好足够即可施放。游戏提交资源消耗与冷却，避免与引擎重复扣费。
