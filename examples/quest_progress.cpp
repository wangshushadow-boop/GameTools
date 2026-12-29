#include <gametools/quest/progress.hpp>

int main() {
    using namespace gametools::quest;
    const auto start = advance(3, {}, {EventKind::Accept});
    if (start.status != QuestStatus::Success) return 1;
    auto state = start.next;
    std::uint64_t last = 8; // 接单时玩家已完成的最新操作
    const auto receive = [&](std::uint64_t operation) {
        const auto plan = credit_once(3, state, last, operation, 2);
        if (plan.status == QuestStatus::Success) {
            state = plan.next;
            last = operation;
        }
        return plan;
    };
    if (receive(9).status != QuestStatus::Success || receive(9).status != QuestStatus::Duplicate ||
        state.current != 2 || !receive(12).became_ready) return 2;
    const auto claim = advance(3, state, {EventKind::Claim});
    return claim.claim_requested && claim.next.stage == Stage::Claimed ? 0 : 3;
}
