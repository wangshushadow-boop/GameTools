#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::inventory {

// 数量为零表示空格，物品编号可以为零。实例标识只随原堆移动，新堆留给调用方编号。
struct Slot {
    std::uint32_t item = 0;
    std::int32_t count = 0;
    std::uint64_t instance = 0;
    bool stackable = true;
    bool operator==(const Slot&) const = default;
};

enum class SlotStatus { Success, InvalidInput, NoCapacity, Overflow };

// 仅修改传入的候选格。所有操作失败时保留原值，同种物品应使用一致的堆叠规则。
[[nodiscard]] SlotStatus move_slot(Slot& from, Slot& to, std::int32_t amount) noexcept;

// 每种物品最多一个目标，未列出的物品保持不动。新堆沿用目标的实例标识。
// 目标与格位不得重叠。不可堆叠的目标只能新增一件。
[[nodiscard]] SlotStatus reconcile_slots(std::span<Slot> slots, std::span<const Slot> targets) noexcept;

// 按物品编号升序整理，合堆保留最早的实例。缩容只把失效格搬到前面的空格。
[[nodiscard]] SlotStatus sort_slots(std::span<Slot> slots) noexcept;
[[nodiscard]] SlotStatus shrink_slots(std::span<Slot> slots, std::size_t capacity) noexcept;

// 交换一个独立物品与外部穿戴格，任一端可空。bag 包含扩展区，旧容量以外必须为空。
// 调用方校验穿戴资格并提供换装前后的可用格数。换下的物品也参与缩容。
[[nodiscard]] SlotStatus exchange_equipped(std::span<Slot> bag, Slot& equipped, std::size_t index,
    std::size_t old_capacity, std::size_t next_capacity) noexcept;

} // namespace gametools::inventory
