#include <gametools/economy/trade.hpp>

int main() {
    using namespace gametools::economy;
    const auto plan = plan_settlement(101, 3, 250, 400, 0);
    if (plan.status != TradeStatus::Success) return 1;
    return plan.buyer_after == 97 && plan.seller_after == 296 && plan.quote.fee == 7 ? 0 : 2;
}
