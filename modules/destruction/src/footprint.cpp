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
            const double dx = b.x - a.x, dy = b.y - a.y;
            const double n = std::hypot(dx, dy);
            if (!std::isfinite(n) || n == 0) return false;
            const double ux = dx / n, uy = dy / n;
            // 先算行列式，避免斜线归一化后将精确共线点判到线外。
            const double area = x * dy - y * dx;
            const double cross = std::isfinite(area) ? area / n : x * uy - y * ux;
            left |= cross > 0;
            right |= cross < 0;
            const double along = -(x * ux + y * uy);
            if (along >= 0 && along <= n && std::abs(cross) <= margin) return true;
        }
        // 经过载荷和某个支点的直线若能将所有支点留在同侧，载荷在凸包外或边界。
        // 边界由上面的线段检查覆盖，外点仍须检查剩余边的容差。
        outside |= !left || !right;
    }
    return !outside;
}

} // namespace gametools::destruction
