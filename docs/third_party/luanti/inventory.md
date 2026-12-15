# 库存、堆叠与配方

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 添加一组物品时的三个层次

1. [ItemStack::addItem](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L401)处理一组物品的合并。[itemFits](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L438)可用于判断是否放得下。物品定义、堆叠上限和元数据会影响结果。
2. [InventoryList::addItem](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L700)先尝试已有非空格，再遍历空格，最终返回剩余物。[roomForItem](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventory.cpp#L763)可以预查整组容量。
3. [IMoveAction::apply](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L232)涉及来源、目标、操作者和游戏规则。知道某格还能放几件，不能代替访问检查。

## 同样的请求可能需要两种语义

背包有两格，每格上限 20。第一格装 18 份木材，第二格装满了其他物品。玩家想再放入 5 份木材。

| 业务选择 | 背包变化 | 调用方责任 |
| --- | --- | --- |
| 允许部分拾取 | 第一格变成 20，剩余 3 份 | 仅从地面扣掉 2 份，保留可再拾取的 3 份 |
| 要求整笔购买成功 | 空间不足，第一格仍为 18 | 不扣款、不扣商店库存 |
| 客户端预览 | 只在副本上计算 | 即使预览通过，正式执行仍核对最新容量 |

GameTools 现有[容器交换](../../../gameplay/economy/inventory/README.md)默认整批成功或拒绝。将上游允许部分放入的接口接到该语义时，必须隔离试算、检查剩余量，再整体发布。不能先改正式背包再用返回值通知购买失败。

## 配方与返还物

[配方管理器](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/craftdef.cpp#L1044)选择匹配项并可按参数[扣减输入](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/craftdef.cpp#L1092)。[ICraftAction::apply](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/inventorymanager.cpp#L877)负责实际制作流程。对照[烹饪](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/craftdef.cpp#L883)与[燃料](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/craftdef.cpp#L986)路径，可以看到材料还可能产生替换物。

例如使用最后一瓶原料会空出一格，同时产出一个成品和一个空瓶。若两者都不能堆叠，只有一个空格仍不足。建议[合成模块](../../../gameplay/economy/crafting/README.md)列出全部产出与返还物，容器在扣料后的副本上检查，失败保留原物。离线工单则保留待领产物，不能重新抽取。

**验证依据**　对照[物品堆叠](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_inventory.cpp#L42)、[序列化往返](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_inventory.cpp#L103)和[无序合成](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_craft.cpp#L77)。另测同名不同元数据、两个玩家争用最后一份材料、拒绝后的数量守恒。
