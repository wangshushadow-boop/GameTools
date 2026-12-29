#include <gametools/skill/grants.hpp>

int main() {
    using gametools::skill::plan_grants;
    using Ids = std::vector<std::int32_t>;
    const auto empty = plan_grants({}, {});
    if (!empty || !empty->grant.empty() || !empty->revoke.empty()) return 1;

    const Ids held{INT32_MAX, 4, 1, 3}, wanted{5, 1, 2, INT32_MAX};
    const auto diff = plan_grants(held, wanted);
    if (!diff || diff->revoke != Ids{3, 4} || diff->grant != Ids{2, 5}) return 2;
    const auto same = plan_grants(held, Ids{1, 3, 4, INT32_MAX});
    if (!same || !same->grant.empty() || !same->revoke.empty()) return 3;
    const auto acquire = plan_grants({}, held), clear = plan_grants(held, {});
    if (!acquire || !clear || !acquire->revoke.empty() || !clear->grant.empty() ||
        acquire->grant != Ids{1, 3, 4, INT32_MAX} || acquire->grant != clear->revoke) return 4;

    for (const auto& bad : {Ids{1, 0}, Ids{-1}, Ids{INT32_MIN}, Ids{2, 3, 2}}) {
        if (plan_grants(held, bad) || plan_grants(bad, wanted)) return 5;
    }
    if (held != Ids{INT32_MAX, 4, 1, 3} || wanted != Ids{5, 1, 2, INT32_MAX}) return 6;
    return 0;
}
