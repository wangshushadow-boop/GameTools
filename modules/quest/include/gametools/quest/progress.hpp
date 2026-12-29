#pragma once
#include <cstdint>

namespace gametools::quest {

enum class Stage { Available, Active, Ready, Claimed };
enum class EventKind { Accept, Progress, Claim };
enum class QuestStatus { Success, InvalidInput, InvalidTransition, Duplicate };

struct QuestState {
    Stage stage = Stage::Available;
    std::int32_t current = 0;

    bool operator==(const QuestState&) const = default;
};

struct QuestEvent {
    EventKind kind;
    std::int32_t delta = 0;
};

struct QuestResult {
    QuestStatus status;
    QuestState next;
    bool became_ready;
    bool claim_requested;
};

// 接单与交单事件的增量为零，进度事件的增量为正。基础状态转换不检查操作编号。
[[nodiscard]] QuestResult advance(std::int32_t target, QuestState state, QuestEvent event) noexcept;

// 同一有序通知流的操作编号从正数开始，允许跳号。成功时调用方一起提交 next 和 operation。
[[nodiscard]] QuestResult credit_once(std::int32_t target, QuestState state, std::uint64_t last_operation,
                                      std::uint64_t operation, std::int32_t delta) noexcept;

} // namespace gametools::quest
