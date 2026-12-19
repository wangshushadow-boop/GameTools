#include <gametools/skill/eligibility.hpp>

namespace gametools::skill {

LearnResult check_learn(bool known, bool prerequisites_met, std::int64_t price,
                        std::int64_t balance) noexcept {
    if (price < 0 || balance < 0) return {LearnStatus::InvalidInput, 0};
    if (known) return {LearnStatus::AlreadyKnown, 0};
    if (!prerequisites_met) return {LearnStatus::MissingPrerequisites, 0};
    if (balance < price) return {LearnStatus::InsufficientFunds, 0};
    return {LearnStatus::Success, price};
}

CastResult check_cast(bool known, bool blocked, std::int32_t available, std::int32_t cost,
                      std::int64_t cooldown_remaining_ms) noexcept {
    if (available < 0 || cost < 0 || cooldown_remaining_ms < 0) return {CastStatus::InvalidInput, 0, 0};
    if (!known) return {CastStatus::NotLearned, 0, 0};
    if (blocked) return {CastStatus::Blocked, 0, 0};
    if (cooldown_remaining_ms > 0) return {CastStatus::Cooldown, 0, cooldown_remaining_ms};
    if (available < cost) return {CastStatus::InsufficientResource, 0, 0};
    return {CastStatus::Success, cost, 0};
}

} // namespace gametools::skill
