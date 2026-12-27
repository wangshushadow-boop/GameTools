#include <gametools/building/stock.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <tuple>

namespace {
using Row = std::array<std::int32_t, 4>;
using Score = std::tuple<bool, int, int>;
constexpr Score impossible{true, 1000, 1000};

// 直接枚举每档用量，以单根优先、总长最短、根数最少为序比较。
bool compare(const Row& lengths, const Row& counts, int length, int lock, int limit) {
    const auto score = [&](const Row& used) {
        int total = 0, pieces = 0;
        for (int i = 0; i < 4; ++i) {
            if (used[i] < 0 || used[i] > counts[i] || (used[i] && lock >= 0 && lock != i))
                return impossible;
            total += lengths[i] * used[i];
            pieces += used[i];
        }
        return total < length || pieces > limit ? impossible : Score{pieces > 1, total, pieces};
    };
    auto best = impossible;
    for (int a = 0; a <= counts[0]; ++a)
    for (int b = 0; b <= counts[1]; ++b)
    for (int c = 0; c <= counts[2]; ++c)
    for (int d = 0; d <= counts[3]; ++d)
        best = std::min(best, score({a, b, c, d}));

    constexpr Row initial{-1, -1, -1, -1};
    auto used = initial;
    const bool ok = gametools::building::plan_stock_span({lengths, counts}, {0, length, lock}, limit, used);
    return best == impossible ? !ok && used == initial : ok && score(used) == best;
}
} // namespace

int main() {
    int cases = 0;
    for (const Row lengths : {Row{1, 5, 10, 20}, Row{2, 4, 12, 24}})
    for (int id = 0; id < 81; ++id) {
        const Row counts{id % 3, id / 3 % 3, id / 9 % 3, id / 27};
        for (int length = 1; length <= 85; ++length)
        for (int lock = -1; lock < 4; ++lock)
        for (int limit : {1, 2, 3, 8}) {
            if (!compare(lengths, counts, length, lock, limit)) {
                std::fprintf(stderr, "base=%d stock=%d length=%d lock=%d limit=%d\n",
                             lengths[0], id, length, lock, limit);
                return 1;
            }
            ++cases;
        }
    }
    std::printf("stock: %d cases\n", cases);
}
