#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::equipment {

struct Item {
    std::uint64_t instance;
    std::uint64_t slots;
    std::uint64_t groups = 0;
    bool operator==(const Item&) const = default;
};

enum class Action { Equip, Unequip };

struct Request {
    Action action;
    Item item; // 卸下只读取实例编号。
};

enum class Status { Success, InvalidInput, Unchanged, NotEquipped, BufferTooSmall };

struct Result {
    Status status;
    std::size_t count = 0;
    std::uint64_t occupied_after = 0;
};

// 每个实例一条记录。输入与输出不得重叠。仅成功时按输入顺序写入待卸实例。
// BufferTooSmall 时 count 为所需长度，其他失败不产生计划。
[[nodiscard]] Result plan_change(std::span<const Item> equipped, std::uint64_t allowed_slots,
                                 Request request, std::span<std::uint64_t> removed_ids) noexcept;

} // namespace gametools::equipment
