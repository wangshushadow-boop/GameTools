#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gametools::skill {

struct GrantPlan {
    std::vector<std::int32_t> revoke;
    std::vector<std::int32_t> grant;
};

// 两组编号可无序，各自必须为不重复的正整数。无效输入不产生计划。
// 结果按编号升序列出需撤销和补授的技能，共有技能保持原状。
[[nodiscard]] std::optional<GrantPlan> plan_grants(std::span<const std::int32_t> granted,
                                                   std::span<const std::int32_t> desired);

} // namespace gametools::skill
