#include <gametools/math/spring.hpp>
#include <algorithm>
#include <cmath>

namespace gametools::math {

double critical_tension(double extension, double separation_speed, double mass,
                        double angular_frequency, double force_limit) noexcept {
    if (extension <= 0 || mass <= 0 || angular_frequency <= 0 || force_limit <= 0 ||
        !std::isfinite(extension) || !std::isfinite(separation_speed) || !std::isfinite(mass) ||
        !std::isfinite(angular_frequency) || !std::isfinite(force_limit)) return 0;

    // 刚度为 mω²，临界阻尼系数为 2mω。绳索不能推开正在靠拢的两端。
    const double acceleration = angular_frequency * angular_frequency * extension +
                                2 * angular_frequency * separation_speed;
    return acceleration > 0 ? std::min(mass * acceleration, force_limit) : 0;
}

} // namespace gametools::math
