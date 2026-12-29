#include <gametools/action/interaction.hpp>
#include <cmath>

namespace gametools::action {

bool prefer_interaction(InteractionRank candidate, std::optional<InteractionRank> current) noexcept {
    const auto valid = [](double d) { return d >= 0 && std::isfinite(d); };
    if (!valid(candidate.distance_squared)) return false;
    if (!current || !valid(current->distance_squared)) return true;
    if (candidate.available != current->available) return candidate.available;
    return candidate.distance_squared < current->distance_squared;
}

} // namespace gametools::action
