#include <gametools/combat/target.hpp>
#include <algorithm>
#include <array>
#include <limits>

int main() {
    using namespace gametools::combat;
    constexpr TargetRank first{0,4.,2};
    std::array targets{first, TargetRank{1,0.,1}, TargetRank{0,5.,1}, TargetRank{0,4.,3}};
    std::array order{0,1,2,3};
    do {
        std::optional<TargetRank> best;
        for (auto i : order)
            if (prefer_target(targets[i], best)) best = targets[i];
        if (!best || best->id != first.id || prefer_target(first, best)) return 1;
    } while (std::next_permutation(order.begin(), order.end()));
    for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        const TargetRank invalid{-1,bad,1};
        if (prefer_target(invalid, {}) || prefer_target(invalid, first) || !prefer_target(first, invalid)) return 2;
    }
    return 0;
}
