#include "benchmark.hpp"
#include <gametools/destruction/collapse.hpp>
#include <cstdio>

namespace {
using namespace gametools::destruction;

template<class Run, class Result>
bool measure(const char* name, Run run, const Result& expected) {
    benchmark::Measurement m{};
    if (benchmark::measure(m, run, [&](const auto& value) { return value == expected; })) return false;
    std::printf("%s median_us=%.2f p95_us=%.2f new=%zu temporary=%zu\n",
                name, m.median_us, m.p95_us, m.allocations, m.temporary);
    return true;
}

bool test_grid(std::size_t width) {
    const auto plane = width * width;
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<StabilityEdge> edges;
    std::vector<NodeLoad> loads;
    std::vector<EdgeCapacity> capacities;
    StabilityResult stable{StabilityStatus::Success};
    LoadResult load{LoadStatus::Success};
    CollapsePlan collapse{CollapseStatus::Success};
    std::vector<NodeId> detached;

    // 八层正交网格，每个节点重 1 N。最优路径沿竖直方向向下分载。
    for (NodeId i = 0; i < 8 * plane; ++i) {
        const auto level = static_cast<std::size_t>(i / plane);
        nodes.push_back({i});
        loads.push_back({i, 1, 8});
        if (level == 0) anchors.push_back({i, 7});
        stable.states.push_back({i, true, 7 - level, level});
        load.nodes.push_back({i, 8 - level});
        (level < 4 ? collapse.remaining : detached).push_back(i);
        const auto connect = [&](NodeId neighbor, bool vertical) {
            const ConnectionId id = edges.size();
            const bool fails = vertical && level == 4;
            edges.push_back({id, neighbor, i, 1, 1});
            capacities.push_back({id, fails ? 3u : 8u});
            stable.edge_ids.push_back(id);
            if (vertical) stable.paths.push_back({id, neighbor, i});
            load.edges.push_back({id, vertical ? 8 - level : 0});
            if (fails) load.overloaded_edges.push_back(id);
        };
        if (i % width) connect(i - 1, false);
        if (i / width % width) connect(i - width, false);
        if (level) connect(i - plane, true);
    }
    // 中层竖边实载 4 N、限载 3 N，首轮断开，下一轮上半部作为一个整体脱落。
    collapse.rounds = {{{}, {}, {}, load.overloaded_edges}, {{}, {detached}}};
    std::printf("grid nodes=%zu edges=%zu overloads=%zu warmup=%d samples=%d\n",
                nodes.size(), edges.size(), load.overloaded_edges.size(), benchmark::warmup, benchmark::samples);
    return measure("D3", [&] { return analyze_stability(nodes, anchors, edges); }, stable) &&
           measure("D4", [&] { return analyze_load(stable, loads, capacities); }, load) &&
           measure("D5", [&] { return plan_collapse(nodes, anchors, edges, loads, capacities, {}, {}, 2); }, collapse);
}
} // namespace

int main() {
    return test_grid(8) && test_grid(16) ? 0 : 1;
}
