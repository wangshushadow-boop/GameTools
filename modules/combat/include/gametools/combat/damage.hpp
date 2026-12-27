#pragma once
#include <cstdint>

namespace gametools::combat {

// 基点单位与输入上限，供规则和调用方的参数校验共用。
inline constexpr std::int32_t full_bp = 10000;
inline constexpr std::int32_t max_critical_bp = 10 * full_bp;

enum class HitStatus { Success, InvalidInput };

} // namespace gametools::combat
