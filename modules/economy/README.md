# 经济与交易

[GameTools](../../README.md) · [接口](include/gametools/economy/trade.hpp) · [单测](tests/trade_test.cpp) · [示例](../../examples/economy_trade.cpp)

链接 `GameTools::Economy`。单价和余额均为非负 64 位有符号整数，单位为最小货币单位，数量为正。`quote` 按整单总额计算卖方承担的费用。费率为 0 至 10000 基点，向下取整。单价 101、数量 3、费率 250 时，买方付 303，卖方收 296，费用 7。

`plan_settlement` 重算报价并预演双方余额，溢出或余额不足时返回原余额。应检查返回值的外层 `status`，合法报价也可能因余额约束而无法成交。两项计算均为常数时间，无堆分配。

游戏维护价格版本与交易资格，检查物品和容量，统一提交双方账户、库存和订单。
