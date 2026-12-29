#pragma once
#include <cstdint>
#include <optional>

namespace gametools::math {

// 取乘积高 32 位，将给定样本映射到闭区间。全域宽度为 2³²，先扩宽再相减。
[[nodiscard]] constexpr std::optional<std::int32_t> map_u32(
    std::uint32_t sample, std::int32_t low, std::int32_t high) noexcept {
    if (low > high) return std::nullopt;
    const auto width = static_cast<std::uint64_t>(std::int64_t{high} - low + 1);
    const auto offset = static_cast<std::int64_t>((sample * width) >> 32);
    return static_cast<std::int32_t>(low + offset);
}

} // namespace gametools::math
