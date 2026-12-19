#include <gametools/loot/draw.hpp>
#include <array>

int main() {
    using namespace gametools::loot;
    using Status = LootStatus;
    const std::uint32_t weights[]{0, 2, 3, 0, 1};
    const std::size_t expected[]{1, 1, 2, 2, 2, 4};
    const auto sum = total_weight(weights);
    if (sum.status != Status::Success || sum.total != 6) return 1;
    for (std::uint32_t ticket = 0; ticket < sum.total; ++ticket) {
        const auto draw = select_entry(weights, ticket);
        if (draw.status != Status::Success || draw.index != expected[ticket]) return 2;
    }
    if (select_entry(weights, 6).status != Status::InvalidTicket) return 3;
    const std::uint32_t zero[]{0, 0};
    if (total_weight({}).status != Status::InvalidInput ||
        select_entry(zero, 0).status != Status::InvalidInput) return 4;
    const std::uint32_t largest[]{UINT32_MAX};
    const auto edge = select_entry(largest, UINT32_MAX - 1);
    if (edge.status != Status::Success || edge.index != 0 ||
        select_entry(largest, UINT32_MAX).status != Status::InvalidTicket) return 5;
    std::array<std::uint32_t, 3> invalid{1, 0, UINT32_MAX};
    const auto before = invalid;
    if (total_weight(invalid).status != Status::Overflow ||
        select_entry(invalid, 0).status != Status::Overflow || invalid != before) return 6;

    // 穷举四格权重表，每个槽命中的票号数应正好等于权重。
    for (unsigned code = 1; code < 256; ++code) {
        std::array<std::uint32_t, 4> table{}, counts{};
        for (unsigned i = 0; i < 4; ++i) table[i] = (code >> (2 * i)) & 3;
        const auto total = total_weight(table);
        if (total.status != Status::Success) return 7;
        for (std::uint32_t ticket = 0; ticket < total.total; ++ticket) {
            const auto result = select_entry(table, ticket);
            if (result.status != Status::Success || result.index >= counts.size()) return 8;
            ++counts[result.index];
        }
        if (counts != table) return 9;
    }
    return 0;
}
