#include <gametools/skill/eligibility.hpp>

namespace gametools::skill {

LearnStatus check_learn(bool known, bool prerequisites_met, std::int64_t price) noexcept {
    if (price < 0) return LearnStatus::InvalidInput;
    if (known) return LearnStatus::AlreadyKnown;
    return prerequisites_met ? LearnStatus::Success : LearnStatus::MissingPrerequisites;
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
