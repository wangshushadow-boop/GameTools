#include <gametools/loot/draw.hpp>

int main() {
    using namespace gametools::loot;
    const std::uint32_t weights[]{0, 2, 3, 0, 1};
    const auto sum = total_weight(weights);
    if (sum.status != LootStatus::Success || sum.total != 6) return 1;
    // 调用方从 [0, 6) 取票，本例固定使用第五张票。
    const auto chosen = select_entry(weights, 4);
    return chosen.status == LootStatus::Success && chosen.index == 2 ? 0 : 2;
}
