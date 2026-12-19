# 合成与生产

[GameTools](../../README.md) · [接口](include/gametools/crafting/recipe.hpp) · [单测](tests/recipe_test.cpp) · [示例](../../examples/crafting_recipe.cpp)

链接 `GameTools::Crafting`。`plan_recipe` 只计算一张配方的批量消耗、产出与缺料。库存与结果按同一个从零开始的物品索引排列。输入、产出表都要非空，每行数量和批数为正，库存非负，结果区不能与输入重叠。

先合并同类项再乘批数，本次产出不能抵扣所需原料。成功和缺料时写出每种物品的明细，多余的结果空间保持不变。`InsufficientMaterials` 可用于显示完整缺料列表，禁止据此扣料。无效输入、溢出或缓冲区不足时保持输出不变，所需长度为库存表长度。

常规成本随配方和库存条数线性增长，单侧总量超过 32 位有符号整数上限时按物品分别复核，无堆分配。游戏负责配方、解锁、工坊计时、扣料、容量、成品入库及领取去重。
