#include <gametools/economy/trade.hpp>
#include <SafeInt.hpp>

namespace gametools::economy {

BalancePlan plan_balance(std::int64_t balance, std::int64_t delta) noexcept {
    if (balance < 0) return {TradeStatus::InvalidInput, balance};
    if (delta < -balance) return {TradeStatus::InsufficientFunds, balance};
    if (delta > INT64_MAX - balance) return {TradeStatus::Overflow, balance};
    return {TradeStatus::Success, balance + delta};
}

BalancePair plan_balances(std::int64_t first, std::int64_t first_delta,
                          std::int64_t second, std::int64_t second_delta) noexcept {
    const auto a = plan_balance(first, first_delta);
    if (a.status != TradeStatus::Success) return {a.status, first, second};
    const auto b = plan_balance(second, second_delta);
    if (b.status != TradeStatus::Success) return {b.status, first, second};
    return {TradeStatus::Success, a.balance_after, b.balance_after};
}

Quote quote(std::int64_t unit_price, std::int32_t quantity, std::int32_t fee_bp) noexcept {
    constexpr std::int32_t scale = 10000;
    if (unit_price < 0 || quantity <= 0 || fee_bp < 0 || fee_bp > scale) {
        return {TradeStatus::InvalidInput, 0, 0, 0};
    }
    std::int64_t gross;
    if (!SafeMultiply(unit_price, quantity, gross)) return {TradeStatus::Overflow, 0, 0, 0};

    // 先拆出整万部分再乘费率，两项之和不会超过总额。
    const auto fee = (gross / scale) * fee_bp + (gross % scale) * fee_bp / scale;
    return {TradeStatus::Success, gross, gross - fee, fee};
}

Settlement plan_settlement(std::int64_t unit_price, std::int32_t quantity,
                           std::int32_t fee_bp, std::int64_t buyer_balance,
                           std::int64_t seller_balance) noexcept {
    if (buyer_balance < 0 || seller_balance < 0) {
        return {TradeStatus::InvalidInput, {TradeStatus::InvalidInput, 0, 0, 0},
                buyer_balance, seller_balance};
    }
    const auto order = quote(unit_price, quantity, fee_bp);
    if (order.status != TradeStatus::Success) return {order.status, order, buyer_balance, seller_balance};
    const auto balances = plan_balances(seller_balance, order.seller_gets, buyer_balance, -order.buyer_pays);
    return {balances.status, order, balances.second_after, balances.first_after};
}

} // namespace gametools::economy
