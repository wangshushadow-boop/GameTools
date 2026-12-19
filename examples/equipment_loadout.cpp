#include <gametools/equipment/loadout.hpp>

int main() {
    using namespace gametools::equipment;
    const Item equipped[]{{7, 1}, {8, 2}, {9, 4}};
    std::uint64_t removed[2]{};
    const auto plan = plan_change(equipped, 7, {Action::Equip, {10, 3}}, removed);
    return plan.status == Status::Success && plan.count == 2 && plan.occupied_after == 7 &&
           removed[0] == 7 && removed[1] == 8 ? 0 : 1;
}
