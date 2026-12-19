#pragma once
#include <span>

namespace gametools::destruction {

struct SupportPoint {
    double x, y;
    bool operator==(const SupportPoint&) const = default;
};

// 支点和载荷投影使用相同局部坐标与长度单位。至少两个不同支点。
// 判断点到支撑凸包的最短距离是否不超过允许偏移，含边界和退化线段。
[[nodiscard]] bool supports_load(std::span<const SupportPoint> points, SupportPoint load,
                                 double margin) noexcept;

} // namespace gametools::destruction
