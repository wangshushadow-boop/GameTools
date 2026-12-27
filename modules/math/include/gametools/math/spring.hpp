#pragma once

namespace gametools::math {

// 临界阻尼的单向弹簧。伸长和分离速度取正，角频率用弧度/秒。
// 长度、速度和力使用一致的单位制。松弛、合力为推力或输入无效时返回零。
[[nodiscard]] double critical_tension(double extension, double separation_speed, double mass,
                                      double angular_frequency, double force_limit) noexcept;

} // namespace gametools::math
