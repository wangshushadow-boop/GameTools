#include <gametools/building/placement.hpp>

int main() {
    using namespace gametools::building;
    const PlacementRequest request{{1.1, 2, 0}, 0.25, 0, 4, false};
    const SlotId slots[]{11, 12};
    const Contact supports[]{{1, 20, 3, 3, true}, {2, 50, 3, 3, true}};
    const Candidate candidates[]{{30, {1, 2, 0}, 0, slots, supports, false}};
    const SlotId occupied[]{10};
    const auto plan = plan_placement(request, candidates, occupied);
    return plan.status == PlacementStatus::Success && plan.candidate_id == 30 &&
           plan.slots.size() == 2 && plan.joints.size() == 2 ? 0 : 1;
}
