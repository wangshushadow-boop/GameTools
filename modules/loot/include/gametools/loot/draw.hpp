#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::loot {

enum class LootStatus { Success, InvalidInput, Overflow, InvalidTicket };

struct WeightResult {
    LootStatus status;
    std::uint32_t total;
};

struct DrawResult {
    LootStatus status;
    std::size_t index;
};

// 权重允许零，整表总权重必须在 1 至 UINT32_MAX 之间。
[[nodiscard]] WeightResult total_weight(std::span<const std::uint32_t> weights) noexcept;

// 票号由调用方在 [0, total) 内生成。仅成功时 index 才是有效的表内索引。
[[nodiscard]] DrawResult select_entry(std::span<const std::uint32_t> weights,
                                      std::uint32_t ticket) noexcept;

} // namespace gametools::loot
