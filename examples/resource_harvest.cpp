#include <gametools/resource/harvest.hpp>

int main() {
    using namespace gametools::resource;
    const auto last = plan_harvest(3, 5, 2, 6);
    if (last.status != HarvestStatus::Success || !last.depleted_now || last.produced != 6) return 1;
    const auto ready = check_respawn(last.remaining_after, 4, 100, 1000, 1100);
    return ready.status == HarvestStatus::Success && ready.respawned && ready.remaining_after == 4 ? 0 : 2;
}
