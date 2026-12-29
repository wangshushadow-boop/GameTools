#include <gametools/math/spring.hpp>
#include <cmath>
#include <limits>

int main() {
    using gametools::math::critical_tension;
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();

    // 刚度 mω²，临界阻尼 2mω。伸长 10、质量 2、ω=7 时加速度为 490。
    if (critical_tension(10, 0, 2, 7, 1e6) != 980) return 1;
    if (critical_tension(10, 5, 2, 7, 1e6) != 2 * (49 * 10 + 2 * 7 * 5)) return 2;
    if (critical_tension(300, 0, 2, 7, 1600) != 1600) return 3;

    // 松弛、刚好绷直、合力为推力或输入无效时不施力。
    if (critical_tension(0, 5, 2, 7, 1e6) != 0 || critical_tension(-1, 5, 2, 7, 1e6) != 0) return 4;
    if (critical_tension(10, -40, 2, 7, 1e6) != 0) return 5;
    if (critical_tension(10, 0, 0, 7, 1e6) != 0 || critical_tension(10, 0, 2, 0, 1e6) != 0 ||
        critical_tension(10, 0, 2, 7, 0) != 0) return 6;
    if (critical_tension(nan, 0, 2, 7, 1e6) != 0 || critical_tension(10, inf, 2, 7, 1e6) != 0 ||
        critical_tension(10, 0, nan, 7, 1e6) != 0 || critical_tension(10, 0, 2, inf, 1e6) != 0 ||
        critical_tension(10, 0, 2, 7, nan) != 0) return 7;

    // 正在靠拢但仍有足够伸长时，阻尼项可以抵消部分回复力，结果仍为拉力。
    const double remaining = critical_tension(10, -20, 2, 7, 1e6);
    if (!(remaining > 0) || remaining != 2 * (49 * 10 + 2 * 7 * -20)) return 8;
    return 0;
}
