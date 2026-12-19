#include "benchmark.hpp"
#include <gametools/destruction/damage.hpp>
#include <gametools/destruction/support.hpp>
#include <gametools/destruction/topology.hpp>
#include <cstdio>
#include <string_view>

namespace {
using namespace gametools::destruction;

struct Grid {
    std::vector<NodeId> nodes, anchors;
    std::vector<Connection> edges;
    std::vector<ConnectionId> cuts;

    explicit Grid(std::size_t width) {
        const auto plane = width * width;
        for (NodeId i = 0; i < 8 * plane; ++i) {
            nodes.push_back(i);
            if (i < plane) anchors.push_back(i);
            if (i % width) edges.push_back({edges.size(), i, i - 1});
            if (i / width % width) edges.push_back({edges.size(), i, i - width});
            if (i >= plane) {
                if (i / plane == 4) cuts.push_back(edges.size());
                edges.push_back({edges.size(), i, i - plane});
            }
        }
    }

    bool correct(const SupportResult& result, bool detached) const {
        const auto& groups = result.detached_groups;
        if (result.status != SupportStatus::Success) return false;
        if (!detached) return groups.empty();
        return groups.size() == 1 && std::ranges::equal(groups.front(), std::span(nodes).last(nodes.size() / 2));
    }
};

template<class Run, class Check>
bool measure(const char* name, Run run, Check check) {
    benchmark::Measurement m{};
    if (benchmark::measure(m, run, check)) return false;
    std::printf("%s median_us=%.2f p95_us=%.2f new=%zu temporary=%zu\n",
                name, m.median_us, m.p95_us, m.allocations, m.temporary);
    return true;
}

// 用链形图分离索引复用收益与碎片分组的分配成本。最后一项每次重建索引。
bool fragments() {
    std::vector<NodeId> nodes;
    std::vector<Connection> edges;
    std::vector<ConnectionId> broken;
    for (NodeId id = 0; id < 4096; ++id) {
        nodes.push_back(id);
        if (id) {
            edges.push_back({id, id - 1, id});
            if (id % 4 == 0) broken.push_back(id);
        }
    }
    const NodeId anchors[]{0};
    const auto index = SupportTopology::build(0, nodes, edges);
    if (!index) return false;
    SupportWorkspace workspace;
    const auto reference = analyze_support(nodes, anchors, edges, broken);
    if (reference.status != SupportStatus::Success || reference.detached_groups.size() != 1023) return false;
    const auto correct = [&](const SupportResult& r) {
        return r.status == SupportStatus::Success && r.detached_groups == reference.detached_groups;
    };
    std::puts("chain nodes=4096 fragments=1023");
    return measure("indexed-stable", [&] { return index->analyze(0, anchors, {}, workspace); },
                   [](const SupportResult& r) { return r.status == SupportStatus::Success && r.detached_groups.empty(); }) &&
           measure("full-fragments", [&] { return analyze_support(nodes, anchors, edges, broken); }, correct) &&
           measure("indexed-fragments", [&] { return index->analyze(0, anchors, broken, workspace); }, correct) &&
           measure("rebuild-fragments", [&] {
               return SupportTopology::build(0, nodes, edges)->analyze(0, anchors, broken, workspace);
           }, correct);
}
}

int main(int argc, char** argv) {
    const bool extended = argc == 2 && std::string_view(argv[1]) == "--large";
    if (argc != 1 && !extended) return 1;
    if (!fragments()) return 8;
    for (std::size_t width : {16u, 32u, 64u}) {
        if (!extended && width != 16) continue;
        Grid g(width);
        std::printf("grid nodes=%zu edges=%zu cuts=%zu\n", g.nodes.size(), g.edges.size(), g.cuts.size());
        const auto solve = [&](std::size_t n) {
            return analyze_support(g.nodes, g.anchors, g.edges, std::span(g.cuts).first(n));
        };
        if (!measure("eight-cuts", [&] { return solve(8); },
                     [&](const auto& r) { return g.correct(r, false); })) return 2;
        if (!measure("one-batch", [&] { return solve(g.cuts.size()); },
                     [&](const auto& r) { return g.correct(r, true); })) return 3;
        if (!measure("eight-batches", [&] {
                std::array<SupportResult, 8> steps;
                for (std::size_t i = 0; i < steps.size(); ++i)
                    steps[i] = solve((i + 1) * g.cuts.size() / steps.size());
                return steps;
            }, [&](const auto& steps) {
                for (std::size_t i = 0; i < steps.size(); ++i)
                    if (!g.correct(steps[i], i + 1 == steps.size())) return false;
                return true;
            })) return 4;

        const auto index = [&] { return SupportTopology::build(1, g.nodes, g.edges); };
        if (!measure("build-index", index, [](const auto& x) { return x.has_value(); })) return 6;
        const auto graph = index();
        SupportWorkspace workspace;
        if (!measure("indexed", [&] { return graph->analyze(1, g.anchors, g.cuts, workspace); },
                     [&](const auto& r) { return g.correct(r, true); })) return 7;
        std::printf("index_bytes=%zu workspace_bytes=%zu\n", graph->reserved_bytes(), workspace.reserved_bytes());

        std::vector<Hit> hits;
        std::vector<Durability> targets;
        for (const auto id : g.cuts) {
            TargetKey key{TargetKind::Joint, id};
            targets.push_back({key, 100, 100});
            hits.push_back({key, 42, 2});
            hits.push_back({key, 62, 2});
        }
        if (!measure("damage", [&] { return plan_damage(targets, hits); }, [&](const auto& r) {
                return r.status == DamageStatus::Success && r.changes.size() == targets.size() &&
                       std::ranges::equal(r.changes, targets, [](const auto& c, const auto& t) {
                           return c.key == t.key && c.before == 100 && !c.after;
                       });
            })) return 5;
    }
}
