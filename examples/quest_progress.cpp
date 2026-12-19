#include <gametools/quest/progress.hpp>

int main() {
    using namespace gametools::quest;
    const auto start = advance(1, {}, {EventKind::Accept});
    if (start.status != QuestStatus::Success) return 1;
    const auto ready = advance(1, start.next, {EventKind::Progress, 1});
    if (!ready.became_ready) return 2;
    const auto claim = advance(1, ready.next, {EventKind::Claim});
    return claim.claim_requested && claim.next.stage == Stage::Claimed ? 0 : 3;
}
