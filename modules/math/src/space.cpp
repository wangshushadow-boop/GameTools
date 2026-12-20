#include <gametools/math/space.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace gametools::math {
namespace {

static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);

bool is_finite(double value) noexcept {
#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__) || defined(_M_FP_FAST)
    // 直接编译源码时，快速浮点模式可将 isfinite 折叠为真。
    // 通过可观察的整数读取保留 IEEE 754 指数检查，避免编译器反推浮点假设。
    constexpr std::uint64_t exponent = 0x7ff0000000000000ULL;
    const volatile auto bits = std::bit_cast<std::uint64_t>(value);
    return (bits & exponent) != exponent;
#else
    return std::isfinite(value);
#endif
}

bool is_finite(Vec3 v) noexcept {
    return is_finite(v.x) && is_finite(v.y) && is_finite(v.z);
}

double max_abs(Vec3 v) noexcept {
    return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
}

Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

constexpr double tiny_limit = std::numeric_limits<double>::min() / std::numeric_limits<double>::epsilon();

// 快速浮点环境可能将次正规数当作零。用整数提取尾数，等比例放大 2^1022。
double lift_tiny(double x) noexcept {
    const auto bits = std::bit_cast<std::uint64_t>(x);
    const auto magnitude = bits & 0x7fffffffffffffffULL;
    if (magnitude < (1ULL << 52)) {
        const double scaled = static_cast<double>(magnitude) * 0x1p-52;
        return (bits >> 63) ? -scaled : scaled;
    }
    return x * 0x1p1022;
}

double log_radius_ratio(double r, double r0) noexcept {
    // 相对差很小时，两个对数可能舍入为同一值。其余情况分开取对数，避免比值溢出。
    const double scale = std::max(r, r0);
    if (std::abs(r - r0) > scale * std::sqrt(std::numeric_limits<double>::epsilon())) {
        return std::log(r) - std::log(r0);
    }
    // 相邻正规半径的差也可能是次正规数，计算相对差前等比例放大。
    if (scale <= tiny_limit) {
        r = lift_tiny(r);
        r0 = lift_tiny(r0);
    }
    return std::log1p((r - r0) / r0);
}

template<std::size_t N>
bool normalize(double (&values)[N]) noexcept {
    double scale = 0;
    for (double x : values) {
        if (!is_finite(x)) {
            return false;
        }
        scale = std::max(scale, std::abs(x));
    }
    // 同时处理次正规分量和相近的正规分量，保留它们之间的比例。
    if (scale < tiny_limit) {
        scale = 0;
        for (double& x : values) {
            x = lift_tiny(x);
            scale = std::max(scale, std::abs(x));
        }
    }
    if (scale == 0) {
        return false;
    }

    double sum = 0;
    for (double& x : values) {
        x /= scale;
        sum += x * x;
    }
    const double inv_length = 1 / std::sqrt(sum);
    for (double& x : values) {
        x *= inv_length;
    }
    return true;
}

} // namespace

std::optional<Vec2> logarithmic_spiral_at_radius(
    double radius, double reference_radius, double growth, double phase) noexcept {
    if (!is_finite(radius) || !is_finite(reference_radius) || !is_finite(growth) ||
        !is_finite(phase) || radius <= 0 || reference_radius <= 0 || growth == 0) {
        return std::nullopt;
    }
    const double angle = phase + log_radius_ratio(radius, reference_radius) / growth;
    if (!is_finite(angle)) {
        return std::nullopt;
    }
    return Vec2{radius * std::cos(angle), radius * std::sin(angle)};
}

std::optional<Vec3> normalized(Vec3 v) noexcept {
    double values[]{v.x, v.y, v.z};
    if (!normalize(values)) {
        return std::nullopt;
    }
    return Vec3{values[0], values[1], values[2]};
}

std::optional<Quat> normalized(Quat q) noexcept {
    double values[]{q.x, q.y, q.z, q.w};
    if (!normalize(values)) {
        return std::nullopt;
    }
    return Quat{values[0], values[1], values[2], values[3]};
}

std::optional<Vec3> rotate(Quat rotation, Vec3 v) noexcept {
    const auto q = normalized(rotation);
    if (!q || !is_finite(v)) {
        return std::nullopt;
    }

    // 最大分量为 m 时，两次叉积的分量分别不超过 2m、4m，求和上界为 13m。
    double scale = 1;
    if (max_abs(v) > std::numeric_limits<double>::max() / 16) {
        scale = 16;
        v = {v.x / scale, v.y / scale, v.z / scale};
    }

    // 展开 q * (v, 0) * 共轭(q) 的向量部。
    const Vec3 u{q->x, q->y, q->z};
    const Vec3 a = cross(u, v);
    const Vec3 b = cross(u, a);
    const Vec3 result{
        (v.x + 2 * (q->w * a.x + b.x)) * scale,
        (v.y + 2 * (q->w * a.y + b.y)) * scale,
        (v.z + 2 * (q->w * a.z + b.z)) * scale};
    if (!is_finite(result)) {
        return std::nullopt;
    }
    return result;
}

} // namespace gametools::math
