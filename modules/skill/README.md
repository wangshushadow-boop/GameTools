# 技能资格与授予

[GameTools](../../README.md) · [公开接口](include/gametools/skill/eligibility.hpp) · [测试](tests/eligibility_test.cpp) · [示例](../../examples/skill_eligibility.cpp)

链接 `GameTools::Skill` 或聚合库。`check_learn(known, prerequisites_met, price)` 依次检查学费非负、尚未学习、满足前置条件。返回 `LearnStatus::Success` 后，用 [Economy](../economy/README.md) 的 `plan_balance(balance, -price)` 检查余额。授予成功后再提交新余额。

`check_cast` 依次检查参数、是否已学、禁用、剩余冷却和可用资源。仅在冷却中返回非零的剩余毫秒值，冷却正好归零、资源恰好足够即可施放。游戏提交资源消耗与冷却，避免与引擎重复扣费。

[授予计划](include/gametools/skill/grants.hpp) 的 `plan_grants(granted, desired)` 比较同一持有者当前已授予和目标技能编号。两组可为空或无序，各组内编号须为不重复的正 32 位整数。输入无效时返回 `std::nullopt`，有效时分别按升序返回 `revoke` 和 `grant`。输入保持不变，共有技能不出现在计划中。换人时由调用方先解除旧持有者的能力与冷却，再从空集恢复新持有者。身份判断、能力实例和提交失败处理均由调用方负责。

[授予测试](tests/grants_test.cpp) 覆盖空集、重绑、部分交集、整组增删、无效编号和重复编号。
