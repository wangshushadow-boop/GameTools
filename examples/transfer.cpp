#include <gametools/inventory/transfer.hpp>

int main() {
    using namespace gametools::inventory;
    const auto plan = plan_transfer(5, 8, 10, 3, TransferPolicy::AllowPartial);
    return plan.status == TransferStatus::Success && plan.quantity == 2 ? 0 : 1;
}
