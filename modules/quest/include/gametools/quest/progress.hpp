#pragma once
#include <cstdint>

namespace gametools::quest {

enum class Stage { Available, Active, Ready, Claimed };
enum class EventKind { Accept, Progress, Claim };
enum class QuestStatus { Success, InvalidInput, InvalidTransition };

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

// 接单与交单事件的增量为零，进度事件的增量为正。事件去重与奖励提交由调用方负责。
[[nodiscard]] QuestResult advance(std::int32_t target, QuestState state, QuestEvent event) noexcept;

} // namespace gametools::quest
