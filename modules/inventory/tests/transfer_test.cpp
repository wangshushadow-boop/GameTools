#include <gametools/inventory/transfer.hpp>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::inventory;
    using S = TransferStatus;
    constexpr auto partial = TransferPolicy::AllowPartial;
    constexpr auto max_count = std::numeric_limits<std::int32_t>::max();
    int failures = 0;
    const auto check = [&](TransferPlan plan, S expected, int quantity, int line) {
        if (plan.status != expected || plan.quantity != quantity) {
            std::fprintf(stderr, "transfer_test.cpp:%d status=%d quantity=%d\n",
                         line, static_cast<int>(plan.status), static_cast<int>(plan.quantity));
            ++failures;
        }
    };
    check(plan_transfer(5, 8, 10, 3), S::NoCapacity, 0, __LINE__);
    check(plan_transfer(5, 8, 10, 3, partial), S::Success, 2, __LINE__);
    check(plan_transfer(2, 0, 10, 3), S::InsufficientSource, 0, __LINE__);
    check(plan_transfer(2, 0, 10, 3, partial), S::Success, 2, __LINE__);
    check(plan_transfer(4, 3, 7, 4), S::Success, 4, __LINE__);
    check(plan_transfer(4, 7, 7, 1, partial), S::NoCapacity, 0, __LINE__);
    check(plan_transfer(0, 0, 7, 1, partial), S::InsufficientSource, 0, __LINE__);
    check(plan_transfer(1, 8, 7, 1), S::InvalidInput, 0, __LINE__);
    check(plan_transfer(-1, 0, 7, 1), S::InvalidInput, 0, __LINE__);
    check(plan_transfer(1, -1, 7, 1), S::InvalidInput, 0, __LINE__);
    check(plan_transfer(1, 0, 7, 0), S::InvalidInput, 0, __LINE__);
    check(plan_transfer(max_count, 1, max_count, max_count, partial),
          S::Success, max_count - 1, __LINE__);
    return failures ? 1 : 0;
}
