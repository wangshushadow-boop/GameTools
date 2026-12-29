#include <gametools/action/interaction.hpp>
#include <initializer_list>
#include <limits>

int main() {
    using namespace gametools::action;
    using Limits = std::numeric_limits<double>;
    // 只有禁用目标时保留最近一项，用于显示拒绝原因。
    const InteractionRank near_blocked{false, 0}, far_ready{true, Limits::max()};
    if (!prefer_interaction(near_blocked, std::nullopt) ||
        !prefer_interaction(far_ready, near_blocked) ||
        prefer_interaction(near_blocked, far_ready)) return 1;
    for (bool available : {false, true}) {
        const InteractionRank current{available, 10};
        if (!prefer_interaction({available, 9}, current) ||
            prefer_interaction({available, 11}, current) ||
            prefer_interaction(current, current)) return 2;
    }
    for (double d : {-1., Limits::quiet_NaN(), Limits::infinity(), -Limits::infinity()}) {
        const InteractionRank invalid{true, d};
        if (prefer_interaction(invalid, std::nullopt) ||
            prefer_interaction(invalid, near_blocked) ||
            !prefer_interaction(near_blocked, invalid)) return 3;
    }
    return 0;
}
