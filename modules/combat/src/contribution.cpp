#include <gametools/combat/contribution.hpp>
#include <cmath>

namespace gametools::combat {

bool qualifies_for_credit(Contribution input) noexcept {
    if (input.hit_life <= 0 || input.hit_life != input.current_life ||
        !(input.distance_squared >= 0 && input.distance_squared <= input.range_squared) ||
        !std::isfinite(input.range_squared) ||
        !(input.at_seconds >= 0 && input.at_seconds <= input.expires_seconds) ||
        !std::isfinite(input.expires_seconds)) return false;

    return input.deadline == Deadline::Inclusive ||
        (input.deadline == Deadline::Exclusive && input.at_seconds < input.expires_seconds);
}

} // namespace gametools::combat
