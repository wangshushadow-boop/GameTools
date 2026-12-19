#include <gametools/destruction/stability.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

using namespace gametools::destruction;

namespace {
struct Graph {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;
    std::vector<ConnectionId> broken{};
    bool operator==(const Graph&) const = default;
};
} // namespace

int main() {
    using S = StabilityStatus;
    using Groups = std::vector<std::vector<NodeId>>;
    int errors = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "stability_test.cpp:%d\n", line);
            ++errors;
        }
    };
    const auto solve = [&](Graph graph) {
        const auto before = graph;
        auto result = analyze_stability(graph.nodes, graph.anchors, graph.edges, graph.broken);
        check(before == graph, __LINE__);
        return result;
    };
    check(solve({}) == StabilityResult{S::Success}, __LINE__);
    Graph bridge{{{1}, {2}, {3}, {4}, {5}}, {{1, 3}},
                 {{10, 1, 2, 1, 1}, {11, 2, 3, 1, 1}, {12, 3, 4, 1, 1}, {13, 4, 5, 1, 1}}};
    const auto first = solve(bridge);
    check(first.status == S::Success && first.states == std::vector<StabilityState>{
              {1, true, 3, 0}, {2, true, 2, 1}, {3, true, 1, 2}, {4, true, 0, 3}, {5}}, __LINE__);
    check(first.separated == std::vector<ConnectionId>{13} && first.detached_groups == Groups{{5}}, __LINE__);
    bridge.anchors.push_back({5, 7});
    const auto both = solve(bridge);
    check(both.detached_groups.empty() && both.states.front() == StabilityState{1, true, 3, 0} &&
          both.states[1] == StabilityState{2, true, 4, 3}, __LINE__);
    std::ranges::reverse(bridge.nodes);
    std::ranges::reverse(bridge.edges);
    std::ranges::reverse(bridge.anchors);
    check(solve(bridge) == both, __LINE__);

    // 无损双向图退化为 D1。枚举同一桥梁所有断边子集。
    std::vector<Connection> physical;
    for (auto& edge : bridge.edges) {
        edge.a_to_b = edge.b_to_a = 0;
        physical.push_back({edge.id, edge.a, edge.b});
    }
    const NodeId nodes[]{1, 2, 3, 4, 5}, anchors[]{1, 5};
    for (unsigned mask = 0; mask < 16; ++mask) {
        bridge.broken.clear();
        for (unsigned i = 0; i < 4; ++i)
            if (mask & (1u << i)) bridge.broken.push_back(10 + i);
        const auto direct = analyze_support(nodes, anchors, physical, bridge.broken);
        const auto stable = solve(bridge);
        check(stable.status == S::Success && stable.detached_groups == direct.detached_groups &&
              stable.separated.empty(), __LINE__);
    }

    // 两墙共挂同一物体。即使双向无损，右墙也不能借挂件获得支撑。
    Graph hanger{{{1}, {2, true}, {3}, {4}}, {{1, 0}},
                 {{1, 1, 2, 0, 0}, {2, 3, 2, 0, 0}, {3, 3, 4, {}, {}}, {4, 3, 1, 0, {}}}};
    const auto wall = solve(hanger);
    check(wall.paths == std::vector<SupportPath>{{1, 1, 2}} &&
          wall.separated == std::vector<ConnectionId>{2, 4} && wall.detached_groups == Groups{{3, 4}}, __LINE__);
    hanger.broken = {4, 3, 3};
    check(solve(hanger).detached_groups == Groups{{3}, {4}}, __LINE__);

    // 无损环和等价平行路径，较长路径不进分载集合。
    constexpr auto max = std::numeric_limits<NodeId>::max();
    Graph ring{{{0}, {1}, {max}}, {{max, max}},
               {{0, max, 1, 0, 0}, {1, 1, 0, 0, 0}, {2, 0, max, 0, 0}, {max, max, 0, 0, {}}}};
    check(solve(ring).paths == std::vector<SupportPath>{{0, max, 1}, {2, max, 0}, {max, max, 0}}, __LINE__);
    ring.anchors.clear();
    check(solve(ring).detached_groups == Groups{{0, 1, max}}, __LINE__);
    ring.anchors = {{max, max}};
    ring.broken = {0, max};
    ring.edges[2].b_to_a = max;
    check(solve(ring).states[1] == StabilityState{1, true, 0, 2}, __LINE__);

    const StabilityResult invalid{S::InvalidInput}, missing{S::MissingReference};
    check(solve({{{1}, {1}}, {}, {}}) == invalid, __LINE__);
    check(solve({{{1}}, {{1, 0}, {1, 1}}, {}}) == invalid, __LINE__);
    check(solve({{{1, true}}, {{1, 0}}, {}}) == invalid, __LINE__);
    check(solve({{{1}}, {{9, 0}}, {{1, 1, 1, 0, 0}}}) == invalid, __LINE__);
    check(solve({{{1}}, {}, {{2, 1, 2, 0, 0}, {2, 1, 3, 0, 0}}}) == invalid, __LINE__);
    check(solve({{{1}}, {{2, 0}}, {}}) == missing, __LINE__);
    check(solve({{{1}}, {}, {{1, 2, 1, 0, 0}}, {1}}) == missing, __LINE__);
    check(solve({{}, {}, {}, {0}}) == missing, __LINE__);
    return errors ? 1 : 0;
}
