#include <gametools/math/space.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::math {
namespace {

bool is_finite(Vec3 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

double max_abs(Vec3 v) noexcept {
    return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
}

Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

} // namespace

std::optional<Vec3> normalized(Vec3 v) noexcept {
    if (!is_finite(v)) {
        return std::nullopt;
    }
    // 先按最大分量缩放，让平方和落在 [1, 3]，避免极大或极小的输入使长度失真。
    const double scale = max_abs(v);
    if (scale == 0) {
        return std::nullopt;
    }
    v = {v.x / scale, v.y / scale, v.z / scale};
    const double inv_length = 1 / std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return Vec3{v.x * inv_length, v.y * inv_length, v.z * inv_length};
}

std::optional<Quat> normalized(Quat q) noexcept {
    const Vec3 axis{q.x, q.y, q.z};
    if (!is_finite(axis) || !std::isfinite(q.w)) {
        return std::nullopt;
    }
    const double scale = std::max(max_abs(axis), std::abs(q.w));
    if (scale == 0) {
        return std::nullopt;
    }
    q = {q.x / scale, q.y / scale, q.z / scale, q.w / scale};
    const double inv_length = 1 / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return Quat{q.x * inv_length, q.y * inv_length, q.z * inv_length, q.w * inv_length};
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
