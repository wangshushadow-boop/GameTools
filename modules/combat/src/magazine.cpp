#include <gametools/combat/magazine.hpp>
#include <algorithm>

namespace gametools::combat {

std::int32_t Magazine::rounds() const noexcept {
    return spent >= 0 && spent < capacity ? capacity - spent : 0;
}

bool Magazine::can_reload() const noexcept {
    return capacity > 0 && spent > 0 && reserve > 0;
}

bool Magazine::auto_reload() const noexcept {
    return can_reload() && spent >= capacity;
}

MagazineAction Magazine::use(bool reload) noexcept {
    if (!reload && reserve >= 0 && rounds() > 0) {
        ++spent;
        return MagazineAction::Fire;
    }
    return can_reload() ? MagazineAction::Reload : MagazineAction::Blocked;
}

std::int32_t Magazine::finish_reload() noexcept {
    if (capacity <= 0 || spent < 0 || reserve < 0) return 0;
    const auto missing = std::min(capacity, spent);
    const auto loaded = std::min(missing, reserve);
    spent = missing - loaded;
    reserve -= loaded;
    return loaded;
}

} // namespace gametools::combat
