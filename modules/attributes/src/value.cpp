#include <gametools/attributes/value.hpp>
#include <algorithm>
#include <SafeInt.hpp>

namespace gametools::attributes {

ValueResult evaluate(std::int32_t base, std::span<const Modifier> modifiers,
                     std::int32_t min_value, std::int32_t max_value) noexcept {
    if (base < 0 || min_value < 0 || max_value < min_value || modifiers.size() > UINT32_MAX)
        return {ValueStatus::InvalidInput, 0};

    // 不超过 UINT32_MAX 个 i32 修正项与一个 i32 初值之和必在 i64 范围内。
    std::int64_t raw = base;
    std::int64_t rate = 10000;
    for (const auto& modifier : modifiers) {
        switch (modifier.kind) {
        case ModifierKind::Flat: raw += modifier.amount; break;
        case ModifierKind::RateBp: rate += modifier.amount; break;
        default: return {ValueStatus::InvalidInput, 0};
        }
    }

    std::int64_t product = 0;
    if (raw > 0 && rate > 0 && !SafeMultiply(raw, rate, product))
        return {ValueStatus::Overflow, 0};
    const auto value = std::clamp<std::int64_t>(product / 10000, min_value, max_value);
    return {ValueStatus::Success, static_cast<std::int32_t>(value)};
}

} // namespace gametools::attributes
