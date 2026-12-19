# 属性

[GameTools](../../README.md) · [公开接口](include/gametools/attributes/value.hpp) · [测试](tests/value_test.cpp) · [示例](../../examples/attributes_value.cpp)

已实现 A1。链接 `GameTools::Attributes` 或聚合库。`evaluate` 计算单个属性，接收非负基础值、固定修正与基点修正、非负上下限。固定修正和基础值之和、基点修正和 10000 之和分别降至最低 0。二者相乘后除以 10000，向下取整再限幅。例如基础 100、固定加 20、比例加 2500 基点得到 150。

修正项至多 UINT32_MAX 条，按类别用 64 位累加，乘法溢出返回 `Overflow`，非法类型或范围返回 `InvalidInput`。拒绝时值为 0，不可提交。单次遍历，无堆分配。持续时间、来源去重、实时生命和体力由调用方管理。每次从基础属性重算，避免穿脱装备重复叠加。
