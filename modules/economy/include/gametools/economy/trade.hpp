#pragma once
#include <cstdint>

namespace gametools::economy {

enum class TradeStatus { Success, InvalidInput, Overflow, InsufficientFunds };

struct BalancePlan {
    TradeStatus status;
    std::int64_t balance_after;
};

struct BalancePair {
    TradeStatus status;
    std::int64_t first_after;
    std::int64_t second_after;
};

struct Quote {
    TradeStatus status;
    std::int64_t buyer_pays;
    std::int64_t seller_gets;
    std::int64_t fee;
};

struct Settlement {
    TradeStatus status;
    Quote quote;
    std::int64_t buyer_after;
    std::int64_t seller_after;
};

// 余额非负。正数入账，负数扣款，拒绝时返回原余额。
[[nodiscard]] BalancePlan plan_balance(std::int64_t balance, std::int64_t delta) noexcept;

// 两项收支一起预演。任一失败都返回原值，先报告第一项错误。
[[nodiscard]] BalancePair plan_balances(std::int64_t first, std::int64_t first_delta,
                                        std::int64_t second, std::int64_t second_delta) noexcept;

// 金额按最小货币单位计，费率按基点计。费用按整单向下取整，由卖方承担。
[[nodiscard]] Quote quote(std::int64_t unit_price, std::int32_t quantity, std::int32_t fee_bp) noexcept;

// 重新核算报价并预演余额。拒绝时保留双方余额，只有外层状态成功时才可提交。
[[nodiscard]] Settlement plan_settlement(std::int64_t unit_price, std::int32_t quantity,
                                         std::int32_t fee_bp, std::int64_t buyer_balance,
                                         std::int64_t seller_balance) noexcept;

} // namespace gametools::economy
