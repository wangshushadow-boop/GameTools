#include <gametools/destruction/collapse.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

using namespace gametools::destruction;

namespace {
struct Graph {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;
    std::vector<NodeLoad> loads;
    std::vector<EdgeCapacity> capacities;
    std::vector<NodeId> destroyed{};
    std::vector<ConnectionId> broken{};
    bool operator==(const Graph&) const = default;
};
} // namespace

int main() {
    using S = CollapseStatus;
    using Ids = std::vector<std::uint64_t>;
    int errors = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "collapse_test.cpp:%d\n", line);
            ++errors;
        }
    };
    const auto solve = [&](Graph graph, std::size_t limit = 8) {
        const auto before = graph;
        const auto plan = plan_collapse(graph.nodes, graph.anchors, graph.edges, graph.loads, graph.capacities,
                                        graph.destroyed, graph.broken, limit);
        check(before == graph, __LINE__);
        return plan;
    };
    check(solve({}) == CollapsePlan{S::Success}, __LINE__);
    Graph bridge{{{10}, {20}, {30}, {40, true}}, {{10, 1}, {20, 1}},
                 {{1, 10, 30, 1, 1}, {2, 20, 30, 1, 1}, {3, 30, 40, 0, {}}},
                 {{10, 0, 20}, {20, 0, 20}, {30, 11, 11}, {40, 0, 0}}, {{1, 8}, {2, 8}, {3, 0}}};
    check(solve(bridge, 1) == CollapsePlan{S::Success, {}, {}, {}, {10, 20, 30, 40}}, __LINE__);
    bridge.broken = {1, 1};
    check(solve(bridge, 1) == CollapsePlan{S::Incomplete}, __LINE__);
    const CollapsePlan failed{S::Success, {}, {1}, {{{}, {}, {}, {2}}, {{}, {{30, 40}}}}, {10, 20}};
    check(solve(bridge, 2) == failed && solve(bridge) == failed, __LINE__);
    bridge.capacities[1].capacity = 11;
    check(solve(bridge, 1) == CollapsePlan{S::Success, {}, {1}, {}, {10, 20, 30, 40}}, __LINE__);
    bridge.destroyed = {30, 30};
    check(solve(bridge) == CollapsePlan{S::Success, {30}, {1, 2, 3}, {{{}, {{40}}}}, {10, 20}}, __LINE__);

    // 非锚超载同时禁用全部入向传播。平台和灯的物理连接保留，装饰边在边界切离。
    bridge.broken.clear();
    bridge.destroyed.clear();
    bridge.loads[2].capacity = 10;
    bridge.edges.push_back({4, 10, 40, {}, {}});
    bridge.capacities.push_back({4, 0});
    const CollapsePlan detached{S::Success, {}, {}, {{{}, {}, {30}}, {{1, 2, 4}, {{30, 40}}}}, {10, 20}};
    check(solve(bridge) == detached, __LINE__);
    bridge.capacities[0].capacity = 5;
    bridge.capacities[1].capacity = 4;
    bridge.loads[2].capacity = 11;
    const CollapsePlan simultaneous{S::Success, {}, {}, {{{}, {}, {}, {1, 2}}, {{4}, {{30, 40}}}}, {10, 20}};
    check(solve(bridge) == simultaneous, __LINE__);
    std::ranges::reverse(bridge.nodes);
    std::ranges::reverse(bridge.edges);
    std::ranges::reverse(bridge.anchors);
    std::ranges::reverse(bridge.loads);
    std::ranges::reverse(bridge.capacities);
    check(solve(bridge) == simultaneous, __LINE__);

    // 撤销锚点 1 后，2 直接支撑 1 和 3，1 不再承担 3 的重量。
    Graph anchors{{{1}, {2}, {3}}, {{1, 2}, {2, 1}},
                  {{1, 2, 1, 0, {}}, {2, 1, 3, 0, {}}, {3, 2, 3, 0, {}}},
                  {{1, 1, 1}, {2, 0, 10}, {3, 8, 8}}, {{1, 10}, {2, 10}, {3, 10}}};
    check(solve(anchors, 2) == CollapsePlan{S::Success, {}, {}, {{{}, {}, {1}, {}, {1}}}, {1, 2, 3}}, __LINE__);
    // 若自身仍超载，再下一轮按普通构件处理。
    anchors.loads[0].capacity = 0;
    check(solve(anchors, 2) == CollapsePlan{S::Incomplete}, __LINE__);
    check(solve(anchors, 3) == CollapsePlan{S::Success, {}, {},
          {{{}, {}, {1}, {}, {1}}, {{}, {}, {1}}, {{1, 2}, {{1}}}}, {2, 3}}, __LINE__);
    anchors.broken = {1, 3};
    check(solve(anchors, 2) == CollapsePlan{S::Success, {}, {1, 3},
          {{{}, {}, {1}, {}, {1}}, {{}, {{1, 3}}}}, {2}}, __LINE__);
    // 一组先移交后，另一组才失去支撑。已移交成员不出现在后续轮次。
    anchors.broken = {1, 2, 3};
    check(solve(anchors, 2) == CollapsePlan{S::Success, {}, {1, 2, 3},
          {{{}, {{3}}, {1}, {}, {1}}, {{}, {{1}}}}, {2}}, __LINE__);
    check(solve({{{2}}, {{2, 1}}, {}, {{2, 0, 10}}, {}}) ==
          CollapsePlan{S::Success, {}, {}, {}, {2}}, __LINE__);

    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    // 首轮两接头各分 1 N，接头 1 超载后另一侧独担 2 N，与自重相加越界。
    Graph late{{{1}, {2}, {3}}, {{1, 0}, {2, 0}}, {{1, 1, 3, 0, {}}, {2, 2, 3, 0, {}}},
               {{1, 0, 1}, {2, max - 1, max}, {3, 2, 2}}, {{1, 0}, {2, 2}}};
    check(solve(late, 1) == CollapsePlan{S::Incomplete}, __LINE__);
    check(solve(late, 2) == CollapsePlan{S::Overflow}, __LINE__);
    Graph invalid{{{0}, {max}}, {{max, 0}}, {{0, 0, max, 0, 0}},
                  {{0, max, max}, {max, 1, max}}, {{0, max}}};
    check(solve(invalid, 0) == CollapsePlan{S::Incomplete}, __LINE__);
    check(solve(invalid) == CollapsePlan{S::Overflow}, __LINE__);
    invalid.destroyed = {0};
    check(solve(invalid) == CollapsePlan{S::Success, {0}, {0}, {}, {max}}, __LINE__);
    invalid.broken = {0, 3};
    check(solve(invalid, 0) == CollapsePlan{S::MissingReference}, __LINE__);
    invalid.broken.clear();
    invalid.capacities.clear();
    check(solve(invalid) == CollapsePlan{S::MissingReference}, __LINE__);
    invalid.loads.push_back({0, 12, 12});
    check(solve(invalid) == CollapsePlan{S::InvalidInput}, __LINE__);
    invalid.loads.pop_back();
    invalid.edges[0].b = 0;
    check(solve(invalid) == CollapsePlan{S::InvalidInput}, __LINE__);
    return errors ? 1 : 0;
}
