#include <gametools/action/action.hpp>
#include <gametools/action/interaction.hpp>
#include <array>

int main() {
    using namespace gametools::action;
    // 攻击和闪避使用全身组，换装在另一互斥组等待。位含义由调用方约定。
    std::array<Slot, 2> slots{};
    if (exclude(slots, 0, 1) != Status::Success) return 1;
    constexpr Mask grounded = 1, stunned = 2, dodge = 4;
    constexpr Spec attack{1, 0, 10, 500, grounded, stunned};
    constexpr Spec evade{2, 0, 20, 300, grounded, stunned, 0, dodge};
    constexpr Spec equip{3, 1, 5, 150};
    constexpr Window cancel_attack[]{{200, 400, dodge}};

    if (!start(slots, attack, grounded).accepted()) return 2;
    if (decide(slots, equip, grounded, {}, BufferMode::OnConflict).status != Status::Buffered) return 3;
    // 最近的物品 41 无法穿戴，选择较远的可用物品 42。
    const auto target = prefer_interaction({true, 4}, InteractionRank{false, 1}) ? 42u : 41u;
    if (offer(slots, 1, {equip.id, equip.priority, 700, target}, 0) != Status::Success) return 4;
    if (advance(slots, 0, 200) != Status::Advanced) return 5;
    if (start(slots, evade, grounded, cancel_attack).status != Status::Interrupted) return 6;

    std::array<Slot, 2> checkpoint{};
    if (capture(slots, checkpoint) != Status::Success) return 7;
    if (advance(slots, 0, 300) != Status::Completed || finish(slots, 0) != Status::Success) return 8;

    // 通过最新标签和业务校验后再消费缓存。这里假定物品 42 仍然可穿戴。
    const auto input = peek(slots, 1, 500);
    if (input.status != Status::Success || input.input.id != equip.id || input.input.payload != 42) return 9;
    if (!start(slots, equip, grounded).accepted() || take(slots, 1, 500).status != Status::Success) return 10;
    if (restore(slots, checkpoint) != Status::Success || slots != checkpoint) return 11;
    return 0;
}
