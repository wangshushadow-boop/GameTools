#include <gametools/combat/strike.hpp>

int main() {
    using namespace gametools::combat;
    const DamagePart parts[]{{100, 20, 0, 2500}};
    const auto hit = resolve_strike({parts, true, 15000}, {60});
    return hit.status == HitStatus::Success && hit.damage == 90 && hit.applied == 60 && hit.downed_now ? 0 : 1;
}
