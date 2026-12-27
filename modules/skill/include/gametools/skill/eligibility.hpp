#pragma once
#include <cstdint>

namespace gametools::skill {

enum class LearnStatus { Success, InvalidInput, AlreadyKnown, MissingPrerequisites };
enum class CastStatus { Success, InvalidInput, NotLearned, Blocked, Cooldown, InsufficientResource };

struct CastResult {
    CastStatus status;
    std::int32_t spend;
    std::int64_t wait_ms;
};

// 学费须非负。资格通过后，调用方再按学费检查并结算钱包。
[[nodiscard]] LearnStatus check_learn(bool known, bool prerequisites_met, std::int64_t price) noexcept;

// 剩余冷却按毫秒传入。拒绝时 spend 为 0，只有冷却中才返回非零 wait_ms。
[[nodiscard]] CastResult check_cast(bool known, bool blocked, std::int32_t available,
                                    std::int32_t cost, std::int64_t cooldown_remaining_ms) noexcept;

} // namespace gametools::skill
