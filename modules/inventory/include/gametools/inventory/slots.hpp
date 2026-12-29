#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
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

// 每种可堆叠物品只列一次。count 是新增量，limit 是该种物品到账后的持有上限。
struct Incoming {
    std::uint32_t item;
    std::int32_t count;
    std::int32_t limit;
};

// 接收全部新增量前最少要移走多少整堆。只读视图须包含空格及可移走的堆。
// 来货可追加到已有同类堆，没有存量则占一格。不可行或输入无效返回空值。
[[nodiscard]] std::optional<std::size_t> minimum_clears(std::span<const Slot> slots,
    std::span<const Incoming> incoming) noexcept;

// 逐件接收 repeated，再一次接收 delivery。预算包含每件一次写入及腾格次数，
// 不含最后的整批写入。跨越上限时保守地先清到至多一堆。输入无效或不可行返回空值。
[[nodiscard]] std::optional<std::size_t> required_writes(std::span<const Slot> slots,
    std::span<const Incoming> repeated, std::span<const Incoming> delivery) noexcept;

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
