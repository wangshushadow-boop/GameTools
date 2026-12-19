# 权重掉落

[GameTools](../../README.md) · [接口](include/gametools/loot/draw.hpp) · [单测](tests/draw_test.cpp) · [示例](../../examples/loot_draw.cpp)

链接 `GameTools::Loot`。用 `total_weight` 获得整表正总权重，调用方在 `[0, total)` 内生成均匀整数票号，再用同一权重表调用 `select_entry`。每行按配置顺序占用与权重相同数量的连续票号。权重为零的行永不命中。

空表、全零、总和超过 `UINT32_MAX`、票号越界都返回错误。仅成功时读取索引。命中表首前也会验证整张表，最坏两次线性扫描，无堆分配。

每次调用只选择一行。游戏负责随机流、无掉落条目、产物、归属、已确定奖励的记录和领取去重。
