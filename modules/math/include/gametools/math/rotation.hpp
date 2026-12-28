#pragma once
#include <gametools/math/space.hpp>
#include <array>
#include <cstddef>

namespace gametools::math {

// 主动旋转按从右到左的顺序合成。单位四元数的共轭即逆旋转。
[[nodiscard]] constexpr Quat multiply(Quat a, Quat b) noexcept {
    return {a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y,
            a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
            a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w,
            a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z};
}

[[nodiscard]] constexpr Quat conjugate(Quat q) noexcept {
    return {-q.x, -q.y, -q.z, q.w};
}

// M 将 Y 取反。M R M 仍是旋转，可用于镜像构件的局部坐标系。
[[nodiscard]] constexpr Quat mirror_y(Quat q) noexcept {
    return {-q.x, q.y, -q.z, q.w};
}

// 高频路径已保证 q 为单位四元数且中间量有限。外部未校验的输入使用 rotate。
[[nodiscard]] constexpr std::array<double, 3> rotate_unit(Quat q, std::array<double, 3> v) noexcept {
    const auto cross = [q](const std::array<double, 3>& p) {
        return std::array{q.y*p[2] - q.z*p[1], q.z*p[0] - q.x*p[2], q.x*p[1] - q.y*p[0]};
    };
    const auto a = cross(v);
    const auto b = cross(a);
    for (int i = 0; i < 3; ++i) v[i] += 2 * (q.w*a[i] + b[i]);
    return v;
}

inline constexpr std::size_t orthogonal_count = 6 * 4;

// 编号按每组六个朝向排列，轮换序号按每面四个转角排列。两者都以 24 为周期。
[[nodiscard]] constexpr std::size_t orthogonal_index(std::size_t turns) noexcept {
    return turns % 4 * 6 + turns / 4 % 6;
}

[[nodiscard]] constexpr std::size_t orthogonal_turns(std::size_t index) noexcept {
    return index % 6 * 4 + index / 6 % 4;
}

namespace rotation_detail {
// 先将局部 Z 转到 +Z、-Z、+X、-X、-Y、+Y，再绕固定 Z 轴转 0、90、180、-90 度。
inline constexpr auto rotations = [] {
    // 保留双精度 π 的半角函数舍入，避免临界格点因分量截断而换侧。
    constexpr double s = 0.7071067811865475;   // sin(π/4)
    constexpr double c = 0.7071067811865476;   // cos(π/4)
    constexpr double w = 6.123233995736766e-17; // cos(π/2)
    constexpr Quat face[]{{}, {1,0,0,w}, {0,s,0,c}, {0,-s,0,c}, {s,0,0,c}, {-s,0,0,c}};
    constexpr Quat yaw[]{{}, {0,0,s,c}, {0,0,1,w}, {0,0,-s,c}};
    std::array<Quat, orthogonal_count> result{};
    for (std::size_t i = 0; i < result.size(); ++i) result[i] = multiply(yaw[i/6],face[i%6]);
    return result;
}();

// 将旋转后的三个基向量还原为带符号的轴编号，整数格点全程无需转浮点数。
inline constexpr auto permutations = [] {
    std::array<std::array<int, 3>, orthogonal_count> result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        for (int axis = 0; axis < 3; ++axis) {
            std::array<double, 3> unit{};
            unit[axis] = 1;
            const auto direction = rotate_unit(rotations[i], unit);
            for (int d = 0; d < 3; ++d) {
                if (direction[d] > .5) result[i][d] = axis+1;
                if (direction[d] < -.5) result[i][d] = -axis-1;
            }
        }
    }
    return result;
}();
} // namespace rotation_detail

[[nodiscard]] constexpr Quat orthogonal_rotation(std::size_t index) noexcept {
    return rotation_detail::rotations[index % orthogonal_count];
}

// T 须能表示各分量及其相反数。
template<class T>
[[nodiscard]] constexpr std::array<T, 3> rotate_orthogonal(std::size_t index, std::array<T, 3> v) noexcept {
    const auto& axes = rotation_detail::permutations[index % orthogonal_count];
    const auto get = [&](int axis) -> T { return axis > 0 ? v[axis-1] : -v[-axis-1]; };
    return {get(axes[0]), get(axes[1]), get(axes[2])};
}

// 先应用 right 再应用 left。带符号的轴置换在 24 个正交旋转内封闭。
[[nodiscard]] constexpr std::size_t compose_orthogonal(std::size_t left, std::size_t right) noexcept {
    const auto& axes = rotation_detail::permutations;
    const auto combined = rotate_orthogonal(left, axes[right % orthogonal_count]);
    for (std::size_t i = 0; i < orthogonal_count; ++i)
        if (axes[i] == combined) return i;
    return orthogonal_count;
}

} // namespace gametools::math
