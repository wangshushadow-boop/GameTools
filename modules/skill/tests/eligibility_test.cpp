#include <gametools/skill/eligibility.hpp>

int main() {
    using namespace gametools::skill;
    const auto learn = [](bool known, bool met, std::int64_t price, std::int64_t balance, LearnStatus status) {
        const auto result = check_learn(known, met, price, balance);
        return result.status == status && result.debit == (status == LearnStatus::Success ? price : 0);
    };
    if (!learn(false, true, 10, 10, LearnStatus::Success) ||
        !learn(false, true, 0, 0, LearnStatus::Success) ||
        !learn(false, true, INT64_MAX, INT64_MAX, LearnStatus::Success)) return 1;
    if (!learn(true, false, 10, 0, LearnStatus::AlreadyKnown) ||
        !learn(false, false, 10, 0, LearnStatus::MissingPrerequisites) ||
        !learn(false, true, 10, 9, LearnStatus::InsufficientFunds)) return 2;
    if (!learn(true, true, -1, 0, LearnStatus::InvalidInput) ||
        !learn(false, true, 0, -1, LearnStatus::InvalidInput)) return 3;

    const auto cast = [](bool known, bool blocked, int available, int cost, std::int64_t ms, CastStatus status) {
        const auto result = check_cast(known, blocked, available, cost, ms);
        return result.status == status && result.spend == (status == CastStatus::Success ? cost : 0) &&
               result.wait_ms == (status == CastStatus::Cooldown ? ms : 0);
    };
    if (!cast(false, true, 2, 3, 1, CastStatus::NotLearned) ||
        !cast(true, true, 2, 3, 1, CastStatus::Blocked) ||
        !cast(true, false, 2, 3, 1, CastStatus::Cooldown) ||
        !cast(true, false, 3, 3, INT64_MAX, CastStatus::Cooldown)) return 4;
    if (!cast(true, false, 2, 3, 0, CastStatus::InsufficientResource) ||
        !cast(true, false, 3, 3, 0, CastStatus::Success) ||
        !cast(true, false, 0, 0, 0, CastStatus::Success)) return 5;
    if (!cast(true, false, -1, 0, 0, CastStatus::InvalidInput) ||
        !cast(true, false, 1, -1, 0, CastStatus::InvalidInput) ||
        !cast(false, false, 1, 0, -1, CastStatus::InvalidInput)) return 6;
    std::int64_t coins = 10;
    coins -= check_learn(false, true, 10, coins).debit;
    coins -= check_learn(true, true, 10, coins).debit;
    if (coins != 0) return 7;
    return 0;
}
