#pragma once
#include <optional>

namespace gametools::math {

// 右手系：+X 向右，+Y 向上，-Z 向前。长度用米，时间用秒，角度用弧度。
struct Vec3 {
    double x = 0;
    double y = 0;
    double z = 0;
};

// 分量顺序为 (x, y, z, w)，w 为实部。默认值表示恒等旋转。
struct Quat {
    double x = 0;
    double y = 0;
    double z = 0;
    double w = 1;
};

// 零长度或含非有限分量时返回空值。
[[nodiscard]] std::optional<Vec3> normalized(Vec3 vector) noexcept;
[[nodiscard]] std::optional<Quat> normalized(Quat rotation) noexcept;

// 主动旋转向量，自动归一化四元数。旋转无效或向量输入、输出非有限时返回空值。
[[nodiscard]] std::optional<Vec3> rotate(Quat rotation, Vec3 vector) noexcept;

} // namespace gametools::math
