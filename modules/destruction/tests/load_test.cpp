#include <gametools/destruction/load.hpp>
#include <algorithm>
#include <cstdio>
#include <limits>

using namespace gametools::destruction;

int main() {
    using S = LoadStatus;
    using Values = std::vector<LoadValue>;
    int errors = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "load_test.cpp:%d\n", line);
            ++errors;
        }
    };
    const auto solve = [&](StabilityResult graph, std::vector<NodeLoad> loads, std::vector<EdgeCapacity> limits) {
        const auto before = graph;
        const auto weights = loads;
        const auto capacities = limits;
        const auto result = analyze_load(graph, loads, limits);
        check(graph == before && loads == weights && limits == capacities, __LINE__);
        return result;
    };
    check(solve(analyze_stability({}, {}, {}), {}, {}) == LoadResult{S::Success}, __LINE__);

    // 菱形支撑，横梁 2—3 虽然完好，两端同高，分载不经横梁。挂件自重计入平台。
    const StabilityNode nodes[]{{1}, {2}, {3}, {4}, {5, true}, {6}};
    const Anchor anchor[]{{1, 2}};
    const StabilityEdge edges[]{{1, 1, 2, 1, 1}, {2, 1, 3, 1, 1}, {3, 2, 3, 0, 0},
                                {4, 3, 4, 1, 1}, {5, 2, 4, 1, 1}, {6, 4, 5, 0, {}}, {7, 4, 6, 1, {}}};
    const auto graph = analyze_stability(nodes, anchor, edges);
    std::vector<NodeLoad> loads{{1, 2, 16}, {2, 2, 7}, {3, 1, 7}, {4, 10, 11}, {5, 1, 1}, {6, 9, 0}};
    std::vector<EdgeCapacity> limits{{1, 7}, {2, 7}, {3, 0}, {4, 6}, {5, 5}, {6, 1}, {7, 0}};
    const auto result = solve(graph, loads, limits);
    check(result == LoadResult{S::Success, {{1, 16}, {2, 7}, {3, 7}, {4, 11}, {5, 1}, {6, 0}},
                  {{1, 7}, {2, 7}, {3, 0}, {4, 6}, {5, 5}, {6, 1}, {7, 0}}}, __LINE__);
    loads[0].capacity = 15;
    limits[3].capacity = 5;
    const auto overloaded = solve(graph, loads, limits);
    check(overloaded.nodes == result.nodes && overloaded.edges == result.edges &&
          overloaded.overloaded_edges == std::vector<ConnectionId>{4} &&
          overloaded.overloaded_nodes == std::vector<NodeId>{1}, __LINE__);
    std::ranges::reverse(loads);
    std::ranges::reverse(limits);
    check(solve(graph, loads, limits) == overloaded, __LINE__);

    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    const StabilityNode chain[]{{0}, {1}};
    const StabilityEdge parallel[]{{max, 1, 0, 1, {}}, {0, 1, 0, 1, {}}};
    const auto pair = analyze_stability(chain, anchor, parallel);
    const std::vector<EdgeCapacity> capacities{{max, max}, {0, max}};
    const std::vector<NodeLoad> full{{0, max, max}, {1, 0, max}};
    check(solve(pair, full, capacities).edges == Values{{0, max / 2 + 1}, {max, max / 2}}, __LINE__);
    check(solve(pair, {{0, max, max}, {1, 1, max}}, capacities) == LoadResult{S::Overflow}, __LINE__);

    const LoadResult invalid{S::InvalidInput}, missing{S::MissingReference};
    check(solve(pair, {{0, 1, 1}, {0, 2, 2}}, {}) == invalid, __LINE__);
    check(solve(pair, {}, {{1, 0}, {1, 0}}) == invalid, __LINE__);
    check(solve(pair, {}, capacities) == missing, __LINE__);
    check(solve(pair, full, {{0, 1}, {1, 1}}) == missing, __LINE__);
    check(solve({StabilityStatus::InvalidInput}, {}, {}) == invalid, __LINE__);
    auto bad = pair;
    bad.paths.clear();
    check(solve(bad, full, capacities) == missing, __LINE__);
    bad = pair;
    bad.paths[1].downstream = 2;
    check(solve(bad, full, capacities) == missing, __LINE__);
    bad = pair;
    bad.paths[1].edge = 0;
    check(solve(bad, full, capacities) == invalid, __LINE__);
    bad = pair;
    bad.paths[1] = {max, 0, 1};
    check(solve(bad, full, capacities) == invalid, __LINE__);
    bad = pair;
    bad.states[0].hops = 0;
    check(solve(bad, full, capacities) == invalid, __LINE__);
    return errors ? 1 : 0;
}
