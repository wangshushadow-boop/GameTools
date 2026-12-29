#include <gametools/quest/progress.hpp>

int main() {
    using namespace gametools::quest;
    using Status = QuestStatus;
    const QuestEvent accept{EventKind::Accept}, progress{EventKind::Progress, 1}, claim{EventKind::Claim};
    const auto unchanged = [](QuestState state, QuestEvent event, Status expected) {
        const auto result = advance(3, state, event);
        return result.status == expected && result.next == state && !result.became_ready && !result.claim_requested;
    };
    if (!unchanged({}, progress, Status::InvalidTransition) ||
        !unchanged({}, claim, Status::InvalidTransition)) return 1;
    const auto start = advance(3, {}, accept);
    if (start.status != Status::Success || start.next != QuestState{Stage::Active, 0} ||
        start.became_ready || start.claim_requested) return 2;
    const auto partial = advance(3, start.next, progress);
    if (partial.status != Status::Success || partial.next != QuestState{Stage::Active, 1} ||
        partial.became_ready || partial.claim_requested ||
        !unchanged(partial.next, accept, Status::InvalidTransition) ||
        !unchanged(partial.next, claim, Status::InvalidTransition)) return 3;
    const auto ready = advance(3, partial.next, {EventKind::Progress, INT32_MAX});
    if (ready.status != Status::Success || ready.next != QuestState{Stage::Ready, 3} ||
        !ready.became_ready || ready.claim_requested ||
        !unchanged(ready.next, progress, Status::Success)) return 4;
    // 奖励提交失败时保留 Ready。重新预演时仍应产生一次交付意图。
    for (int attempt = 0; attempt < 2; ++attempt) {
        const auto done = advance(3, ready.next, claim);
        if (done.status != Status::Success || done.next != QuestState{Stage::Claimed, 3} ||
            done.became_ready || !done.claim_requested ||
            !unchanged(done.next, claim, Status::InvalidTransition) ||
            !unchanged(done.next, progress, Status::Success)) return 5;
    }
    if (advance(0, {}, accept).status != Status::InvalidInput ||
        !unchanged({Stage::Available, 1}, accept, Status::InvalidInput) ||
        !unchanged({Stage::Active, -1}, progress, Status::InvalidInput) ||
        !unchanged({Stage::Active, 3}, progress, Status::InvalidInput) ||
        !unchanged({Stage::Ready, 2}, claim, Status::InvalidInput) ||
        !unchanged({Stage::Claimed, 4}, claim, Status::InvalidInput) ||
        !unchanged({static_cast<Stage>(99), 0}, accept, Status::InvalidInput)) return 6;
    if (!unchanged(start.next, {EventKind::Progress, 0}, Status::InvalidInput) ||
        !unchanged({}, {EventKind::Accept, 1}, Status::InvalidInput) ||
        !unchanged(ready.next, {EventKind::Claim, 1}, Status::InvalidInput) ||
        !unchanged({}, {static_cast<EventKind>(99)}, Status::InvalidInput)) return 7;
    const auto exact = advance(INT32_MAX, {Stage::Active, INT32_MAX - 1}, progress);
    if (!exact.became_ready || exact.next != QuestState{Stage::Ready, INT32_MAX}) return 8;

    // 接单前的操作、重发和更早的旧操作均不得增加进度或重发达标通知。
    const auto rejected = [](QuestState state, std::uint64_t operation, int delta, Status expected) {
        const auto result = credit_once(3, state, 12, operation, delta);
        return result.status == expected && result.next == state && !result.became_ready && !result.claim_requested;
    };
    const auto step = credit_once(3, start.next, 9, 12, 2);
    if (step.status != Status::Success || step.next != QuestState{Stage::Active, 2} ||
        step.became_ready || step.claim_requested) return 9;
    if (!rejected(start.next, 11, 1, Status::Duplicate) ||
        !rejected(step.next, 12, INT32_MAX, Status::Duplicate) ||
        !rejected(ready.next, 12, 1, Status::Duplicate)) return 10;
    if (!rejected(step.next, 0, 1, Status::InvalidInput) ||
        !rejected(step.next, 13, 0, Status::InvalidInput) ||
        !rejected(step.next, 13, -1, Status::InvalidInput) ||
        !rejected({Stage::Active, 3}, 13, 1, Status::InvalidInput) ||
        !rejected({}, 13, 1, Status::InvalidTransition) ||
        !rejected(ready.next, 13, 1, Status::InvalidTransition) ||
        !rejected({Stage::Claimed, 3}, 13, 1, Status::InvalidTransition)) return 11;
    const auto finish = credit_once(3, step.next, 12, UINT64_MAX, INT32_MAX);
    if (finish.status != Status::Success || finish.next != ready.next ||
        !finish.became_ready || finish.claim_requested) return 12;
    if (credit_once(3, finish.next, UINT64_MAX, 1, 1).status != Status::Duplicate) return 13;
    return 0;
}
