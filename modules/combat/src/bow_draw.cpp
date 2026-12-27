#include <gametools/combat/draw.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace gametools::combat {

bool Draw::valid() const noexcept {
    return std::isfinite(duration) && duration > 0 && minimum_fraction >= 0 && minimum_fraction < 1;
}

float Draw::strength(double elapsed) const noexcept {
    if (!valid() || !std::isfinite(elapsed)) return 0;
    return static_cast<float>(std::clamp(elapsed / duration, 0., 1.));
}

double Draw::release_at(double started) const noexcept {
    if (!valid() || !std::isfinite(started)) return std::numeric_limits<double>::infinity();
    return started + duration * minimum_fraction;
}

std::int32_t Draw::power(float strength, std::int32_t base, std::int32_t bonus) const noexcept {
    if (!valid() || !std::isfinite(strength) || base < 0 || bonus < 0) return 0;
    const float fraction = static_cast<float>(std::clamp((strength - minimum_fraction) / (1. - minimum_fraction), 0., 1.));
    const auto extra = fraction == 1.f ? bonus : std::llround(static_cast<float>(bonus) * fraction);
    const auto room = std::numeric_limits<std::int32_t>::max() - base;
    return base + static_cast<std::int32_t>(std::min<long long>(extra, room));
}

} // namespace gametools::combat
