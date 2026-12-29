# 背包

[GameTools](../../README.md) · [单堆栈转移](include/gametools/inventory/transfer.hpp) · [多物品增减](include/gametools/inventory/batch.hpp) · [多格背包](include/gametools/inventory/slots.hpp)

## 数量结算

`select_quantity(total, requested, reserve)` 将选量限制在 `[1, total - reserve]`。保留量默认为 0，拆堆时传 1。保留量为负或没有可选数量时返回 0。

`plan_transfer` 根据源数量、目标数量、目标上限、请求数量和转移策略，计算两个同类堆栈间的可转移数量或拒绝原因。支持整笔和部分转移。调用方检查物品类型和访问权限，复核容器版本并提交两个槽位。

[批量增减](include/gametools/inventory/batch.hpp)按同一索引对应同一种物品，传入数量、带符号的增量和各堆栈上限。三组视图等长、互不重叠。整批检查通过才写入数量，拒绝时所有槽位保持原值。两次线性扫描，无额外堆分配。调用方负责索引映射、并发控制和版本管理。

## 多格背包

[格位接口](include/gametools/inventory/slots.hpp)接收可写的候选格，成功原地更新，失败保持原值。数量为零表示空格，物品和实例编号均可为零。同类物品须使用一致的堆叠规则。不可堆叠物品每格只放一件。数量上限为有符号 32 位整数的最大值，游戏规定的持有上限可先用 `apply_batch` 检查。

| 接口 | 规则 |
| --- | --- |
| `move_slot` | 拆到空格时新堆实例为零。同类合并保留目标实例，整堆移至空格或交换时携带原实例。 |
| `reconcile_slots` | 每种目标物品只列一次，数量是结算后的总量。先从靠后的堆扣除，增加时补第一堆，保留玩家拆分的格位。新品按目标顺序填入最早的空格，使用目标中给出的实例。未列出的物品保持不动。不可堆叠的目标仅支持新增一件。 |
| `sort_slots` | 按物品编号升序排列，合堆保留原先最靠前的实例，独立物品保持同类相对顺序。 |
| `shrink_slots` | 将容量以外的物品按原顺序搬到前面的空格，不强制合堆。 |
| `exchange_equipped` | 普通格与外部穿戴格交换，按新容量安置换下的独立物品和失效格中的内容。失败时两侧均不变。调用方确定装备规则和前后容量。 |

设格数为 N，目标数为 M。移动为常数时间，按总量调整格位为 O(NM + M² + N)，整理为 O(N²)，缩容与换装为 O(N)。五个接口面向小型容器，无堆分配。调用方负责选择有效格位、分配新实例、校验版本，最后一起提交数量与格位。见[格位测试](tests/slots_test.cpp)。

2026-12-27 在 Win64、MSVC 19.38、Release 下运行[格位计时](../../tests/verification/benchmarks/slots.cpp)。满包 35 格、8 种目标物品交替结算，单次中位数 332 ns，P95 为 353 ns，未观察到堆分配。未计入游戏对象转换和网络提交。

## 验收场景

目标剩余两个位置，请求转入三件。整笔模式拒绝，部分模式返回两件。详见 [接口](include/gametools/inventory/transfer.hpp) 与 [测试](tests/transfer_test.cpp)。
