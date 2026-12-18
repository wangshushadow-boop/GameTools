#include <gametools/inventory/batch.hpp>

namespace gametools::inventory {

BatchStatus apply_batch(std::span<std::int32_t> counts,
                        std::span<const std::int32_t> deltas,
                        std::span<const std::int32_t> capacities) noexcept {
    if (counts.size() != deltas.size() || counts.size() != capacities.size()) {
        return BatchStatus::InvalidInput;
    }
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (counts[i] < 0 || counts[i] > capacities[i]) return BatchStatus::InvalidInput;
        if (deltas[i] < -counts[i]) return BatchStatus::InsufficientSource;
        if (deltas[i] > capacities[i] - counts[i]) return BatchStatus::NoCapacity;
    }
    for (std::size_t i = 0; i < counts.size(); ++i) counts[i] += deltas[i];
    return BatchStatus::Success;
}

} // namespace gametools::inventory
