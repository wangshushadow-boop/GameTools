#pragma once
#include <cstdint>
#include <span>

namespace gametools::attributes {

enum class ModifierKind { Flat, RateBp };
enum class ValueStatus { Success, InvalidInput, Overflow };

struct Modifier {
    ModifierKind kind;
    std::int32_t amount;
};

struct ValueResult {
    ValueStatus status;
    std::int32_t value;
};

// 先累加固定值，再乘以修正后的倍率（10000 基点为一倍），向下取整后限幅。
// 基础值和上下限均非负，修正项可为负。拒绝时 value 为 0。
[[nodiscard]] ValueResult evaluate(std::int32_t base, std::span<const Modifier> modifiers,
                                   std::int32_t min_value, std::int32_t max_value) noexcept;

} // namespace gametools::attributes
