# 经济与交易

[GameTools](../../README.md) · [接口](include/gametools/economy/trade.hpp) · [单测](tests/trade_test.cpp) · [示例](../../examples/economy_trade.cpp)

链接 `GameTools::Economy`。单价和余额均为非负 64 位有符号整数，单位为最小货币单位，数量为正。`quote` 按整单总额计算卖方承担的费用。费率为 0 至 10000 基点，向下取整。单价 101、数量 3、费率 250 时，买方付 303，卖方收 296，费用 7。

`plan_balance(balance, delta)` 预演单笔收支，正数入账，负数扣款。非法余额、余额不足或溢出时保留原余额。`plan_balances` 按传入顺序预演两项收支，任一失败时两项均保留原值。`plan_settlement` 重算报价并按同一规则检查买卖双方。检查外层 `status`，只有整笔交易成功才写入余额。

游戏维护价格版本与交易资格，检查物品和容量，统一提交双方账户、库存和订单。
