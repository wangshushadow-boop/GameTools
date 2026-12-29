#include <gametools/combat/draw.hpp>
#include <cmath>
#include <cstdint>
#include <limits>

int main() {
    using namespace gametools::combat;
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();

    const Draw bow{0.8, 0.4};
    if (bow.strength(0) != 0.f || bow.strength(0.4) != 0.5f || bow.strength(0.8) != 1.f ||
        bow.strength(1.2) != 1.f || bow.strength(-0.1) != 0.f) return 1;
    if (bow.release_at(1.5) != 1.5 + 0.8 * 0.4) return 2;
    if (bow.power(0.4f, 20, 20) != 20 || bow.power(0.7f, 20, 20) != 30 ||
        bow.power(1.f, 20, 20) != 40 || bow.power(0.f, 20, 20) != 20) return 3;
    if (bow.power(1.2f, 20, 20) != 40 || bow.power(-0.1f, 20, 20) != 20) return 4;

    // 最短蓄力比例为零时，一开始就按完整进度线性增加额外威力。
    const Draw instant{1.0, 0.0};
    if (instant.strength(0.25) != 0.25f || instant.release_at(3) != 3 ||
        instant.power(0.f, 10, 10) != 10 || instant.power(0.5f, 10, 10) != 15 ||
        instant.power(1.f, 10, 10) != 20) return 5;

    if (bow.power(1.f, INT32_MAX, 10) != INT32_MAX ||
        bow.power(1.f, INT32_MAX - 3, 10) != INT32_MAX) return 6;

    const Draw invalid[]{{0, 0.4}, {-1, 0.4}, {0.8, 1.0}, {0.8, -0.1}, {nan, 0.4}, {inf, 0.4}};
    for (const Draw& bad : invalid) {
        if (bad.strength(0.4) != 0.f || std::isfinite(bad.release_at(1)) || bad.power(1.f, 20, 20) != 0)
            return 7;
    }
    if (bow.strength(nan) != 0.f || std::isfinite(bow.release_at(nan)) ||
        bow.power(std::numeric_limits<float>::quiet_NaN(), 20, 20) != 0 ||
        bow.power(1.f, -1, 20) != 0 || bow.power(1.f, 20, -1) != 0) return 8;
    return 0;
}
