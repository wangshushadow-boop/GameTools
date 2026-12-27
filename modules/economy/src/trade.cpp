#include <gametools/economy/trade.hpp>
#include <SafeInt.hpp>

namespace gametools::economy {

BalancePlan plan_balance(std::int64_t balance, std::int64_t delta) noexcept {
    if (balance < 0) return {TradeStatus::InvalidInput, balance};
    if (delta < -balance) return {TradeStatus::InsufficientFunds, balance};
    if (delta > INT64_MAX - balance) return {TradeStatus::Overflow, balance};
    return {TradeStatus::Success, balance + delta};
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
    const auto seller = plan_balance(seller_balance, order.seller_gets);
    if (seller.status != TradeStatus::Success) return {seller.status, order, buyer_balance, seller_balance};
    const auto buyer = plan_balance(buyer_balance, -order.buyer_pays);
    if (buyer.status != TradeStatus::Success) return {buyer.status, order, buyer_balance, seller_balance};
    return {TradeStatus::Success, order, buyer.balance_after, seller.balance_after};
}

} // namespace gametools::economy
