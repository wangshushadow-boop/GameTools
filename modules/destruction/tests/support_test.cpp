#include <gametools/destruction/support.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <vector>

using namespace gametools::destruction;

namespace {

struct Graph {
    std::vector<NodeId> nodes;
    std::vector<NodeId> anchors;
    std::vector<Connection> connections;
    std::vector<ConnectionId> broken;

    bool operator==(const Graph&) const = default;
};

} // namespace

int main() {
    using S = SupportStatus;
    using Groups = std::vector<std::vector<NodeId>>;
    int failures = 0;
    const auto check = [&](Graph graph, S status, const Groups& groups, int line) {
        const auto before = graph;
        const auto result = analyze_support(graph.nodes, graph.anchors, graph.connections, graph.broken);
        if (result.status != status || result.detached_groups != groups || graph != before) {
            std::fprintf(stderr, "support_test.cpp:%d status=%d groups=%zu input_changed=%d\n",
                         line, static_cast<int>(result.status), result.detached_groups.size(), graph != before);
            ++failures;
        }
    };

    // 两端固定的桥面。中缝 c 是否保留决定桥面整体落下还是分成两片。
    Graph bridge{{10, 20, 30, 40, 50, 60}, {10, 60},
                 {{'a', 10, 20}, {'b', 20, 30}, {'c', 30, 40}, {'d', 40, 50}, {'e', 50, 60}}, {}};
    check(bridge, S::Success, {}, __LINE__);
    bridge.broken = {'b'};
    check(bridge, S::Success, {}, __LINE__);
    bridge.broken = {'b', 'd'};
    check(bridge, S::Success, {{30, 40}}, __LINE__);
    bridge.broken = {'b', 'c', 'd'};
    check(bridge, S::Success, {{30}, {40}}, __LINE__);
    bridge.broken = {'a', 'e'};
    check(bridge, S::Success, {{20, 30, 40, 50}}, __LINE__);
    check({{10, 30, 40, 50, 60}, {10, 60}, {{'c', 30, 40}, {'d', 40, 50}, {'e', 50, 60}}, {'d'}},
          S::Success, {{30, 40}}, __LINE__);
    check({bridge.nodes, {}, bridge.connections, {}}, S::Success, {{10, 20, 30, 40, 50, 60}}, __LINE__);

    bridge.broken = {'a', 'c', 'e'};
    check(bridge, S::Success, {{20, 30}, {40, 50}}, __LINE__);
    std::ranges::reverse(bridge.nodes);
    std::ranges::reverse(bridge.connections);
    std::ranges::reverse(bridge.anchors);
    bridge.broken = {'e', 'c', 'a', 'c'};
    check(bridge, S::Success, {{20, 30}, {40, 50}}, __LINE__);
    bridge.broken.push_back('z');
    check(bridge, S::InvalidInput, {}, __LINE__);

    // 孤点、环、并行接头以及稀疏 ID。
    constexpr auto max_id = std::numeric_limits<NodeId>::max();
    check({}, S::Success, {}, __LINE__);
    check({{max_id, 9, 0}, {9, 9}, {}, {}}, S::Success, {{0}, {max_id}}, __LINE__);
    check({{max_id, 0}, {0}, {{0, max_id, 0}, {max_id, 0, max_id}}, {max_id}},
          S::Success, {}, __LINE__);
    check({{max_id, 0}, {0}, {{0, max_id, 0}, {max_id, 0, max_id}}, {max_id, 0}},
          S::Success, {{max_id}}, __LINE__);
    check({{4, 2, 5, 1, 3}, {4}, {{1, 1, 5}, {2, 3, 1}, {3, 5, 3}, {4, 4, 5}}, {4}},
          S::Success, {{1, 3, 5}, {2}}, __LINE__);

    // 断开的连接也必须是合法输入。拒绝时不返回任何部分分组。
    check({{1, 2, 1}, {}, {}, {}}, S::InvalidInput, {}, __LINE__);
    check({{1, 2, 3}, {}, {{1, 1, 2}, {1, 2, 3}}, {1}}, S::InvalidInput, {}, __LINE__);
    check({{1, 2}, {}, {{1, 3, 1}}, {1}}, S::InvalidInput, {}, __LINE__);
    check({{1, 2}, {}, {{1, 1, 3}}, {}}, S::InvalidInput, {}, __LINE__);
    check({{1, 2}, {}, {{1, 1, 1}}, {1}}, S::InvalidInput, {}, __LINE__);
    check({{1, 2}, {1, 3}, {}, {}}, S::InvalidInput, {}, __LINE__);
    check({{}, {}, {}, {1}}, S::InvalidInput, {}, __LINE__);
    return failures ? 1 : 0;
}
