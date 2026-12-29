#include <gametools/skill/grants.hpp>

#include <algorithm>
#include <iterator>

namespace gametools::skill {

std::optional<GrantPlan> plan_grants(std::span<const std::int32_t> granted,
                                     std::span<const std::int32_t> desired) {
    const auto valid = [](auto& ids) {
        std::sort(ids.begin(), ids.end());
        return ids.empty() || (ids.front() > 0 && std::adjacent_find(ids.begin(), ids.end()) == ids.end());
    };
    std::vector<std::int32_t> before(granted.begin(), granted.end());
    std::vector<std::int32_t> after(desired.begin(), desired.end());
    if (!valid(before) || !valid(after)) return std::nullopt;

    GrantPlan plan;
    std::set_difference(before.begin(), before.end(), after.begin(), after.end(), std::back_inserter(plan.revoke));
    std::set_difference(after.begin(), after.end(), before.begin(), before.end(), std::back_inserter(plan.grant));
    return plan;
}

} // namespace gametools::skill
