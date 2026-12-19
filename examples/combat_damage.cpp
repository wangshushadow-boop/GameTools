#include <gametools/combat/damage.hpp>

int main() {
    using namespace gametools::combat;
    const auto hit = resolve_hit(100, 20, true, 15000, 2500, 60);
    return hit.status == HitStatus::Success && hit.damage == 90 && hit.applied == 60 && hit.downed_now ? 0 : 1;
}
