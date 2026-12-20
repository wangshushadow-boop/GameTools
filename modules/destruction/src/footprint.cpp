#include <gametools/destruction/footprint.hpp>
#include <cmath>

namespace gametools::destruction {

bool supports_load(std::span<const SupportPoint> points, SupportPoint load, double margin) noexcept {
    const auto valid = [](SupportPoint p) { return std::isfinite(p.x) && std::isfinite(p.y); };
    if (points.size() < 2 || !valid(load) || !std::isfinite(margin) || margin < 0) return false;
    bool distinct = false;
    for (const auto p : points) {
        if (!valid(p) || !valid({p.x - load.x, p.y - load.y})) return false;
        distinct |= p != points.front();
    }
    if (!distinct) return false;

    // 小型支点集直接枚举线段，无需分配凸包。外点的最近位置必在某条边或端点。
    bool outside = false;
    for (const auto a : points) {
        const double x = a.x - load.x, y = a.y - load.y;
        const double length = std::hypot(x, y);
        if (length <= margin) return true;
        if (!std::isfinite(length)) return false;
        bool left = false, right = false;
        for (const auto b : points) {
            if (a == b) continue;
            double dx = b.x - a.x, dy = b.y - a.y;
            double n = std::hypot(dx, dy);
            if (!std::isfinite(n) || n == 0) return false;
            // 极端尺度下按 2 的幂缩放边，保留斜线共线性。两向量都不大时，
            // 将边长提到 2^450 附近，避免最小的次正规偏差乘以不足 1 的系数后消失。
            if (n < 0x1p-450 || n > 0x1p450 || length < 0x1p-450 || length > 0x1p450) {
                const int target = n <= 0x1p450 && length <= 0x1p450 ? 450 : -1;
                const int shift = target - std::ilogb(n);
                dx = std::scalbn(dx, shift);
                dy = std::scalbn(dy, shift);
                n = std::hypot(dx, dy);
            }
            const double area = x * dy - y * dx;
            left |= area > 0;
            right |= area < 0;
            // 两端分别判断投影方向，避免端外的微小偏移舍入到线段长度。
            if (std::abs(area) <= margin * n && x * dx + y * dy <= 0 &&
                (b.x - load.x) * dx + (b.y - load.y) * dy >= 0) return true;
        }
        // 经过载荷和某个支点的直线若能将所有支点留在同侧，载荷在凸包外或边界。
        // 边界由上面的线段检查覆盖，外点仍须检查剩余边的容差。
        outside |= !left || !right;
    }
    return !outside;
}

} // namespace gametools::destruction
