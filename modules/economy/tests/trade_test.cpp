#include <gametools/economy/trade.hpp>

int main() {
    using namespace gametools::economy;
    using Status = TradeStatus;
    const auto order = quote(101, 3, 250);
    if (order.status != Status::Success || order.buyer_pays != 303 ||
        order.seller_gets != 296 || order.fee != 7) return 1;
    const auto plan = plan_settlement(101, 3, 250, 303, 10);
    if (plan.status != Status::Success || plan.buyer_after != 0 || plan.seller_after != 306 ||
        plan.quote.fee != 7 || plan.quote.seller_gets != order.seller_gets) return 2;
    const auto free = plan_settlement(0, INT32_MAX, 10000, 0, INT64_MAX);
    if (free.status != Status::Success || free.buyer_after != 0 || free.seller_after != INT64_MAX) return 3;

    const auto reject = [](std::int64_t price, std::int32_t count, std::int32_t rate,
                           std::int64_t buyer, std::int64_t seller, Status expected) {
        const auto result = plan_settlement(price, count, rate, buyer, seller);
        return result.status == expected && result.buyer_after == buyer && result.seller_after == seller;
    };
    if (!reject(101, 3, 250, 302, 10, Status::InsufficientFunds) ||
        !reject(INT64_MAX, 2, 0, INT64_MAX, 0, Status::Overflow) ||
        !reject(1, 1, 0, 1, INT64_MAX, Status::Overflow) ||
        !reject(1, 1, 0, 0, INT64_MAX, Status::Overflow)) return 4;
    if (!reject(-1, 1, 0, 2, 0, Status::InvalidInput) || !reject(1, 0, 0, 2, 0, Status::InvalidInput) ||
        !reject(1, 1, -1, 2, 0, Status::InvalidInput) || !reject(1, 1, 10001, 2, 0, Status::InvalidInput) ||
        !reject(1, 1, 0, -1, 0, Status::InvalidInput) || !reject(1, 1, 0, 2, -1, Status::InvalidInput)) return 5;
    const auto full = quote(INT64_MAX, 1, 10000);
    if (full.status != Status::Success || full.fee != INT64_MAX || full.seller_gets != 0) return 6;
    const auto half = quote(INT64_MAX, 1, 5000);
    if (half.status != Status::Success || half.fee != INT64_MAX / 2 || half.seller_gets != INT64_MAX / 2 + 1) return 7;
    // 小金额可安全直接相乘，对照拆分求整算法的所有费率。
    for (int rate = 0; rate <= 10000; ++rate) {
        const auto result = quote(12345, 27, rate);
        if (result.status != Status::Success || result.buyer_pays != 12345 * 27 ||
            result.fee != 12345LL * 27 * rate / 10000 ||
            result.buyer_pays != result.seller_gets + result.fee) return 8;
    }
    const auto check = [](std::int64_t balance, std::int64_t delta, Status expected, std::int64_t after) {
        const auto result = plan_balance(balance, delta);
        return result.status == expected && result.balance_after == after;
    };
    if (!check(10, 5, Status::Success, 15) || !check(10, -10, Status::Success, 0) ||
        !check(0, INT64_MAX, Status::Success, INT64_MAX) || !check(INT64_MAX, 0, Status::Success, INT64_MAX)) return 9;
    if (!check(-1, 1, Status::InvalidInput, -1) || !check(10, -11, Status::InsufficientFunds, 10) ||
        !check(INT64_MAX, INT64_MIN, Status::InsufficientFunds, INT64_MAX) ||
        !check(INT64_MAX, 1, Status::Overflow, INT64_MAX)) return 10;
    const auto paid = plan_balances(8, -8, 2, -2);
    if (paid.status != Status::Success || paid.first_after || paid.second_after) return 11;
    const auto shortfall = plan_balances(8, -8, 1, -2);
    if (shortfall.status != Status::InsufficientFunds || shortfall.first_after != 8 || shortfall.second_after != 1) return 12;
    const auto invalid = plan_balances(-1, 1, INT64_MAX, 1);
    if (invalid.status != Status::InvalidInput || invalid.first_after != -1 || invalid.second_after != INT64_MAX) return 13;
    return 0;
}
