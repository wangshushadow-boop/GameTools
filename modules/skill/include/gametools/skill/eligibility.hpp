#pragma once
#include <cstdint>

namespace gametools::skill {

enum class LearnStatus { Success, InvalidInput, AlreadyKnown, MissingPrerequisites, InsufficientFunds };
enum class CastStatus { Success, InvalidInput, NotLearned, Blocked, Cooldown, InsufficientResource };

struct LearnResult {
    LearnStatus status;
    std::int64_t debit;
};

struct CastResult {
    CastStatus status;
    std::int32_t spend;
    std::int64_t wait_ms;
};

// 所有数量非负。金额按最小货币单位传入，拒绝时不建议扣款。
[[nodiscard]] LearnResult check_learn(bool known, bool prerequisites_met, std::int64_t price,
                                      std::int64_t balance) noexcept;

// 剩余冷却按毫秒传入。拒绝时 spend 为 0，只有冷却中才返回非零 wait_ms。
[[nodiscard]] CastResult check_cast(bool known, bool blocked, std::int32_t available,
                                    std::int32_t cost, std::int64_t cooldown_remaining_ms) noexcept;

} // namespace gametools::skill
