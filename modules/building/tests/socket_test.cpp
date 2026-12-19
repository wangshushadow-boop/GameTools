#include <gametools/building/socket.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "socket_test.cpp:%d\n", line); ++failures; }
    };
    constexpr auto max_id = std::numeric_limits<std::uint64_t>::max();
    std::array<Socket, 2> a{{{{0, 1}, {1, 2, 3}, 5, -1}, {{0, 0}, {}, 0, 2}}};
    std::array<Socket, 6> b{{
        {{max_id, max_id}, {}, 0, -2, SocketUse::Attachment},
        {{max_id, 1}, {1, 2, 3}, 5, 1},
        {{20, 1}, {}, 0, -2, SocketUse::Decoration},
        {{21, 1}, {}, 0, -2, SocketUse::Structural, 2, 2},
        {{22, 1}, {}, 0, 2},
        {{23, 1}, {}, 1, -2}
    }};
    const auto before = b;
    const auto match = match_sockets(a, b);
    check(match.status == SocketStatus::Success && b == before, __LINE__);
    check(match.pairs == std::vector<SocketPair>{
        {{0, 0}, b[2].key, SocketUse::Decoration}, {{0, 0}, b[0].key, SocketUse::Attachment},
        {{0, 1}, b[1].key, SocketUse::Structural}}, __LINE__);
    check(match.conflicts == std::vector<SocketConflict>{
        {{0, 0}, b[3].key, SocketConflictReason::Full},
        {{0, 0}, b[4].key, SocketConflictReason::Direction},
        {{0, 0}, b[5].key, SocketConflictReason::Type}}, __LINE__);
    std::ranges::reverse(b);
    std::ranges::reverse(a);
    check(match_sockets(a, b) == match, __LINE__);
    check(match_sockets({}, {}) == SocketMatches{SocketStatus::Success}, __LINE__);
    const SocketMatches invalid{SocketStatus::InvalidInput};
    check(match_sockets(a, a) == invalid, __LINE__);
    for (int i = 0; i < 5; ++i) {
        auto bad = b;
        if (i == 0) bad.back().key = bad[1].key;
        if (i == 1) bad.back().used = 2;
        if (i == 2) bad.back().capacity = 0;
        if (i == 3) bad.back().direction = -4;
        if (i == 4) bad.back().use = static_cast<SocketUse>(3);
        const auto snapshot = bad;
        check(match_sockets(a, bad) == invalid && bad == snapshot, __LINE__);
    }
    b.back().key = {0, 9};
    b.back().position = {1, 2, 3};
    check(match_sockets(a, b).conflicts.back().reason == SocketConflictReason::SameInstance, __LINE__);
    return failures != 0;
}
