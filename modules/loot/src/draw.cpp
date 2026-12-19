#include <gametools/loot/draw.hpp>
#include <SafeInt.hpp>

namespace gametools::loot {

WeightResult total_weight(std::span<const std::uint32_t> weights) noexcept {
    std::uint32_t total = 0;
    for (const auto weight : weights) {
        if (!SafeAdd(total, weight, total)) return {LootStatus::Overflow, 0};
    }
    return {total ? LootStatus::Success : LootStatus::InvalidInput, total};
}

DrawResult select_entry(std::span<const std::uint32_t> weights, std::uint32_t ticket) noexcept {
    // 先验证整张表，命中前部条目也不能掩盖尾部溢出。
    const auto sum = total_weight(weights);
    if (sum.status != LootStatus::Success) return {sum.status, 0};
    if (ticket >= sum.total) return {LootStatus::InvalidTicket, 0};
    for (std::size_t index = 0; index < weights.size(); ++index) {
        if (ticket < weights[index]) return {LootStatus::Success, index};
        ticket -= weights[index];
    }
    return {LootStatus::InvalidTicket, 0};
}

} // namespace gametools::loot
