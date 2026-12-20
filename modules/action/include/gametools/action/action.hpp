#pragma once
#include <cstdint>
#include <span>

namespace gametools::action {

using Mask = std::uint64_t;

struct Spec {
    std::uint32_t id = 0;
    std::uint32_t group = 0;
    std::int32_t priority = 0;
    std::int64_t duration_ms = 0;
    Mask required = 0;
    Mask blocked = 0;
    Mask granted = 0;
    Mask category = 0;
};

struct Window {
    std::int64_t begin_ms;
    std::int64_t end_ms;
    Mask mask;
};

struct Timeline {
    std::uint32_t id = 0;
    std::uint32_t serial = 0;
    std::int32_t priority = 0;
    std::int64_t duration_ms = 0;
    std::int64_t elapsed_ms = 0;
    Mask granted = 0;

    [[nodiscard]] bool complete() const noexcept { return id != 0 && elapsed_ms == duration_ms; }
    [[nodiscard]] std::int64_t remaining_ms() const noexcept { return duration_ms - elapsed_ms; }
    bool operator==(const Timeline&) const = default;
};

// 每组保留一个输入。payload 由调用方解释，例如指向已保存瞄准数据的编号。
struct Pending {
    std::uint32_t id = 0;
    std::int32_t priority = 0;
    std::int64_t expires_ms = 0;
    std::uint64_t payload = 0;

    bool operator==(const Pending&) const = default;
};

struct Slot {
    Timeline active{};
    Pending pending{};
    Mask excludes = 0;

    bool operator==(const Slot&) const = default;
};

enum class BufferMode { Never, OnConflict, WhenBlocked };
enum class Status {
    Success, InvalidInput, Overflow, MissingTags, BlockedTags, Conflict, Occupied,
    Started, Interrupted, Buffered, Advanced, Completed, Idle, NotComplete,
    LowerPriority, Empty, Expired, Mismatch
};

struct Decision {
    Status status;
    std::uint32_t blocking_group = UINT32_MAX;

    [[nodiscard]] bool accepted() const noexcept {
        return status == Status::Started || status == Status::Interrupted;
    }
};

struct InputResult {
    Status status;
    Pending input{};
};

// 一个角色使用 1 至 64 组。互斥关系对称，组号从 0 开始。
[[nodiscard]] Status exclude(std::span<Slot> slots, std::uint32_t a, std::uint32_t b,
                             bool enabled = true) noexcept;
[[nodiscard]] Mask granted_tags(std::span<const Slot> slots) noexcept;
[[nodiscard]] Mask cancel_mask(std::int64_t elapsed_ms, std::span<const Window> windows) noexcept;

// windows 由目标组当前动作提供，区间左闭右开。跨组互斥不可打断。
// Buffered 表示可以尝试缓存，调用方另用 offer 写入。start 只在准入成功时修改时间线。
[[nodiscard]] Decision decide(std::span<const Slot> slots, const Spec& spec, Mask tags,
                              std::span<const Window> windows = {},
                              BufferMode mode = BufferMode::Never) noexcept;
[[nodiscard]] Decision start(std::span<Slot> slots, const Spec& spec, Mask tags,
                             std::span<const Window> windows = {}) noexcept;
[[nodiscard]] Status advance(std::span<Slot> slots, std::uint32_t group, std::int64_t delta_ms,
                             bool paused = false) noexcept;
[[nodiscard]] Status finish(std::span<Slot> slots, std::uint32_t group) noexcept;
[[nodiscard]] Status cancel(std::span<Slot> slots, std::uint32_t group) noexcept;
[[nodiscard]] Status reset(std::span<Slot> slots) noexcept;

// 绝对仿真毫秒。到期即不可用，过期输入可由任意优先级的新输入覆盖。
[[nodiscard]] Status offer(std::span<Slot> slots, std::uint32_t group, Pending input,
                           std::int64_t now_ms) noexcept;
[[nodiscard]] InputResult peek(std::span<const Slot> slots, std::uint32_t group,
                               std::int64_t now_ms) noexcept;
[[nodiscard]] InputResult take(std::span<Slot> slots, std::uint32_t group,
                               std::int64_t now_ms) noexcept;

// 保存与恢复使用等长的不重叠数组。恢复前校验所有组及当前互斥配置。
[[nodiscard]] Status capture(std::span<const Slot> slots, std::span<Slot> snapshot) noexcept;
[[nodiscard]] Status restore(std::span<Slot> slots, std::span<const Slot> snapshot) noexcept;

// 调用方保证 point 来自同一角色、同组、同一动作实例。Timeline 不记录角色和组号。
// 校验时间线合法性，要求 id、serial、priority、duration_ms、granted 相同，elapsed_ms 不大于当前进度。
// 成功只写目标组的 elapsed_ms，保留当前输入缓存。拒绝时所有槽不变。
[[nodiscard]] Status rewind(std::span<Slot> slots, std::uint32_t group, const Timeline& point) noexcept;

} // namespace gametools::action
