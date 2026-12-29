#include <gametools/quest/progress.hpp>
#include <algorithm>

namespace gametools::quest {
namespace {

bool valid_state(std::int32_t target, QuestState state) noexcept {
    switch (state.stage) {
    case Stage::Available:
        return state.current == 0;
    case Stage::Active:
        return state.current >= 0 && state.current < target;
    case Stage::Ready:
    case Stage::Claimed:
        return state.current == target;
    }
    return false;
}

} // namespace

QuestResult advance(std::int32_t target, QuestState state, QuestEvent event) noexcept {
    const QuestResult invalid{QuestStatus::InvalidInput, state, false, false};
    if (target <= 0 || !valid_state(target, state)) return invalid;
    switch (event.kind) {
    case EventKind::Accept:
        if (event.delta != 0) return invalid;
        if (state.stage == Stage::Available) return {QuestStatus::Success, {Stage::Active, 0}, false, false};
        break;
    case EventKind::Progress:
        if (event.delta <= 0) return invalid;
        if (state.stage == Stage::Available) break;
        if (state.stage != Stage::Active) return {QuestStatus::Success, state, false, false};
        state.current += std::min(event.delta, target - state.current);
        if (state.current == target) state.stage = Stage::Ready;
        return {QuestStatus::Success, state, state.stage == Stage::Ready, false};
    case EventKind::Claim:
        if (event.delta != 0) return invalid;
        if (state.stage == Stage::Ready) return {QuestStatus::Success, {Stage::Claimed, target}, false, true};
        break;
    default:
        return invalid;
    }
    return {QuestStatus::InvalidTransition, state, false, false};
}

QuestResult credit_once(std::int32_t target, QuestState state, std::uint64_t last_operation,
                        std::uint64_t operation, std::int32_t delta) noexcept {
    if (!operation) return {QuestStatus::InvalidInput, state, false, false};
    const auto plan = advance(target, state, {EventKind::Progress, delta});
    if (plan.status != QuestStatus::Success) return plan;
    if (operation <= last_operation) return {QuestStatus::Duplicate, state, false, false};
    if (state.stage != Stage::Active) return {QuestStatus::InvalidTransition, state, false, false};
    return plan;
}

} // namespace gametools::quest
