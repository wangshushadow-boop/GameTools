#pragma once
#include <optional>

namespace gametools::math {

struct Vec2 {
    double x = 0;
    double y = 0;
};

// 按半径求对数螺线上的点。参考半径处角度为 phase，growth 为每弧度的对数增长率。
// 半径必须为正，增长率非零。输入或计算结果非有限时返回空值。
[[nodiscard]] std::optional<Vec2> logarithmic_spiral_at_radius(
    double radius, double reference_radius, double growth, double phase = 0) noexcept;

// 右手系：+X 向右，+Y 向上，-Z 向前。长度用米，时间用秒，角度用弧度。
struct Vec3 {
    double x = 0;
    double y = 0;
    double z = 0;
};

// 恒定外加速度和线性阻力下的位移。时间和阻力系数须非负，阻力系数单位为每秒。
[[nodiscard]] std::optional<Vec3> displacement(
    Vec3 velocity, Vec3 acceleration, double seconds, double drag) noexcept;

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
