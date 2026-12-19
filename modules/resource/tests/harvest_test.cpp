#include <gametools/resource/harvest.hpp>
#include <array>

int main() {
    using namespace gametools::resource;
    using Status = HarvestStatus;
    const auto batch = plan_harvest(3, 5, 2, 6);
    if (batch.status != Status::Success || batch.taken != 3 || batch.produced != 6 ||
        batch.remaining_after != 0 || !batch.depleted_now) return 1;
    const auto partial = plan_harvest(3, 1, 2, 6);
    if (partial.status != Status::Success || partial.remaining_after != 2 ||
        partial.depleted_now || partial.taken != 1 || partial.produced != 2) return 2;
    const auto limit = plan_harvest(INT32_MAX, INT32_MAX, 1, INT32_MAX);
    if (limit.status != Status::Success || limit.produced != INT32_MAX || !limit.depleted_now) return 3;

    const auto rejects = [](std::array<std::int32_t, 4> args, Status expected) {
        const auto result = plan_harvest(args[0], args[1], args[2], args[3]);
        return result.status == expected && result.remaining_after == args[0] &&
               !result.taken && !result.produced && !result.depleted_now;
    };
    if (!rejects({3, 5, 2, 5}, Status::NoCapacity) || !rejects({0, 2, 2, 2}, Status::Depleted) ||
        !rejects({INT32_MAX, INT32_MAX, INT32_MAX, 0}, Status::Overflow)) return 4;
    if (!rejects({-1, 1, 1, 2}, Status::InvalidInput) || !rejects({0, 0, 2, 2}, Status::InvalidInput) ||
        !rejects({1, 1, 0, 1}, Status::InvalidInput) || !rejects({1, 1, 1, -1}, Status::InvalidInput)) return 5;

    const auto early = check_respawn(0, 3, 100, 1000, 1099);
    if (early.status != Status::Success || early.respawned || early.remaining_after != 0) return 6;
    const auto ready = check_respawn(0, 3, 100, 1000, 1100);
    if (ready.status != Status::Success || !ready.respawned || ready.remaining_after != 3) return 7;
    const auto again = check_respawn(ready.remaining_after, 3, 100, 1000, 5100);
    if (again.status != Status::Success || again.respawned || again.remaining_after != 3) return 8;
    if (check_respawn(2, 3, 0, 0, 10).remaining_after != 2 ||
        !check_respawn(0, 3, INT64_MAX, 0, INT64_MAX).respawned ||
        !check_respawn(0, 3, 0, INT64_MAX, INT64_MAX).respawned ||
        check_respawn(0, 3, INT64_MAX, 1, INT64_MAX).respawned) return 9;
    const auto bad = check_respawn(4, 3, 0, 1, 10);
    if (bad.status != Status::InvalidInput || bad.remaining_after != 4 || bad.respawned ||
        check_respawn(0, 3, 1, 0, 0).status != Status::InvalidInput ||
        check_respawn(0, 0, 0, 1, 0).status != Status::InvalidInput ||
        check_respawn(0, 1, -1, 1, 0).status != Status::InvalidInput ||
        check_respawn(0, 1, 0, -1, 0).status != Status::InvalidInput) return 10;
    return 0;
}
