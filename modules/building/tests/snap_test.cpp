#include <gametools/building/snap.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "snap_test.cpp:%d\n", line); ++failures; }
    };
    // 两根柱的接口类型不同，恰好产生同一个桥面原点。
    std::array<Socket, 2> offsets{{{{30, 1}, {-1, 0, 0}, 1, -2}, {{30, 2}, {1, 0, 0}, 2, -2}}};
    std::array<Socket, 2> targets{{{{20, 0}, {9, 5, 0}, 1, 2}, {{50, 0}, {11, 5, 0}, 2, 2}}};
    const OrientedTemplate shape[]{{3, 0, offsets}};
    const auto before = offsets;
    const auto result = generate_poses(shape, targets);
    check(result.status == SocketStatus::Success && offsets == before, __LINE__);
    check(result.poses == std::vector<SnapPose>{{3, 0, {10, 5, 0}, {
        {{30, 1}, {20, 0}, SocketUse::Structural}, {{30, 2}, {50, 0}, SocketUse::Structural}}}}, __LINE__);
    std::ranges::reverse(offsets);
    std::ranges::reverse(targets);
    check(generate_poses(shape, targets) == result, __LINE__);
    const OrientedTemplate repeated[]{shape[0], shape[0]};
    check(generate_poses(repeated, targets) == PoseResult{SocketStatus::InvalidInput}, __LINE__);
    const OrientedTemplate rotations[]{ {3, 5, offsets}, shape[0] };
    auto rotated = generate_poses(rotations, targets);
    check(rotated.poses.size() == 2 && rotated.poses.front().orientation == 0, __LINE__);
    auto another = offsets;
    for (auto& socket : another) socket.key.instance = 31;
    const OrientedTemplate inconsistent[]{{3, 2, another}, {3, 1, {}}, shape[0]};
    check(generate_poses(inconsistent, targets) == PoseResult{SocketStatus::InvalidInput}, __LINE__);
    another[0].key.instance = targets.front().key.instance;
    const OrientedTemplate mixed[]{{4, 0, another}};
    check(generate_poses(mixed, targets) == PoseResult{SocketStatus::InvalidInput}, __LINE__);
    another[1].key.instance = another[0].key.instance;
    check(generate_poses(mixed, targets) == PoseResult{SocketStatus::InvalidInput}, __LINE__);

    // 从墙找地基，反过来以地基为起点也能定位墙。
    Socket wall[]{{{1, 0}, {0, -2, 0}, 0, -2}};
    Socket base[]{{{2, 0}, {0, 1, 0}, 0, 2}};
    const OrientedTemplate forward[]{{1, 0, wall}}, reverse[]{{2, 0, base}};
    const auto up = generate_poses(forward, base);
    const auto down = generate_poses(reverse, wall);
    check(up.poses.size() == 1 && up.poses.front().origin[1] == 3, __LINE__);
    check(down.poses.size() == 1 && down.poses.front().origin[1] == -3, __LINE__);
    wall[0].used = 1;
    check(generate_poses(forward, base) == PoseResult{SocketStatus::Success}, __LINE__);
    wall[0].used = 0;
    base[0].position[1] = std::numeric_limits<std::int64_t>::max();
    check(generate_poses(forward, base) == PoseResult{SocketStatus::CoordinateOverflow}, __LINE__);
    wall[0].position[1] = 1;
    base[0].position[1] = std::numeric_limits<std::int64_t>::min();
    check(generate_poses(forward, base) == PoseResult{SocketStatus::CoordinateOverflow}, __LINE__);

    // 仅一个目标与一个偏移匹配。原点恰好可表示，只有另一端平移后越界。
    const auto check_edge = [&](std::int64_t position, int inward, std::uint32_t type) {
        std::array<Socket, 1> target{{{{50, 0}, {position, 0, 0}, type, 2}}};
        const auto original = target;
        const auto input = offsets;
        check(generate_poses(shape, target) == PoseResult{SocketStatus::CoordinateOverflow} &&
              target == original && offsets == input, __LINE__);
        // 向内移动一格，另一端恰在边界，原点落在目标之前的位置。
        target[0].position[0] += inward;
        const SnapPose expected{3, 0, {position, 0, 0}, {{{30, type}, {50, 0}, SocketUse::Structural}}};
        check(generate_poses(shape, target) == PoseResult{SocketStatus::Success, {expected}}, __LINE__);
    };
    for (int order = 0; order < 2; ++order) {
        check_edge(std::numeric_limits<std::int64_t>::max() - 1, -1, 1);
        check_edge(std::numeric_limits<std::int64_t>::min() + 1, 1, 2);
        std::ranges::reverse(offsets);
    }
    offsets[0].key = offsets[1].key;
    check(generate_poses(shape, targets) == PoseResult{SocketStatus::InvalidInput}, __LINE__);
    return failures != 0;
}
