#include <gametools/destruction/load.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <random>

namespace {
using namespace gametools::destruction;
constexpr std::size_t count = 6;
using Loss = std::optional<std::uint64_t>;

// 小图对照：逐条枚举简单路径，不剪枝。编号直接作下标。
bool trial(std::mt19937& random) {
    std::vector<StabilityNode> nodes;
    std::vector<Anchor> anchors;
    std::vector<NodeLoad> loads;
    std::array<bool, count> fixed{};
    std::vector<StabilityState> expected;
    for (NodeId i = 0; i < count; ++i) {
        nodes.push_back({i, random() % 5 == 0});
        fixed[i] = !nodes.back().attachment && random() % 3 == 0;
        if (fixed[i]) anchors.push_back({i, random() % 7});
        expected.push_back({i});
        loads.push_back({i, random() % 12, 100});
    }
    std::vector<StabilityEdge> edges;
    std::vector<ConnectionId> broken;
    std::vector<EdgeCapacity> capacities;
    const auto loss = [&]() -> Loss {
        const auto n = random() % 4;
        return n == 3 ? std::nullopt : Loss(n);
    };
    for (ConnectionId i = 0; i < 10; ++i) {
        const auto u = random() % count;
        edges.push_back({i, u, (u + 1 + random() % (count - 1)) % count, loss(), loss()});
        capacities.push_back({i, 100});
        if (random() % 6 == 0) broken.push_back(i);
    }
    auto cut = [&](ConnectionId id) { return std::ranges::find(broken, id) != broken.end(); };
    auto visit = [&](auto& self, NodeId u, std::uint64_t budget, std::size_t hops, unsigned path) -> void {
        auto& best = expected[u];
        if (!best.reachable || budget > best.remaining || (budget == best.remaining && hops < best.hops))
            best = {u, true, budget, hops};
        if (nodes[u].attachment) return;
        for (const auto& e : edges) {
            if (cut(e.id) || (e.a != u && e.b != u)) continue;
            const auto v = e.a == u ? e.b : e.a;
            const auto cost = e.a == u ? e.a_to_b : e.b_to_a;
            if (!cost || budget < *cost || fixed[v] || (path & (1u << v))) continue;
            self(self, v, budget - *cost, hops + 1, path | (1u << v));
        }
    };
    for (auto [id, budget] : anchors) visit(visit, id, budget, 0, 1u << id);
    const auto s = analyze_stability(nodes, anchors, edges, broken);
    if (s.status != StabilityStatus::Success || expected != s.states) return false;

    // 从最长路径开始，按连接编号轮流传回 1 N，独立检查所有最优支点和载荷。
    std::array<std::uint64_t, count> weight{};
    std::vector<std::uint64_t> force(edges.size());
    std::vector<SupportPath> paths;
    for (auto state : expected) if (state.reachable) weight[state.node] = loads[state.node].weight;
    for (auto depth = count - 1; depth > 0; --depth) {
        for (const auto& state : expected) {
            if (state.hops != depth) continue;
            const auto v = state.node;
            std::vector<SupportPath> options;
            for (const auto& e : edges) {
                if (cut(e.id) || (e.a != v && e.b != v)) continue;
                const auto u = e.a == v ? e.b : e.a;
                const auto cost = e.a == v ? e.b_to_a : e.a_to_b;
                if (!cost || nodes[u].attachment || !expected[u].reachable) continue;
                if (expected[u].hops + 1 == depth && expected[u].remaining == state.remaining + *cost)
                    options.push_back({e.id, u, v});
            }
            if (options.empty()) return false;
            paths.insert(paths.end(), options.begin(), options.end());
            for (std::uint64_t n = 0; n < weight[v]; ++n) {
                const auto& option = options[n % options.size()];
                ++weight[option.upstream];
                ++force[option.edge];
            }
        }
    }
    std::ranges::sort(paths, {}, &SupportPath::edge);
    if (paths != s.paths) return false;
    const auto l = analyze_load(s, loads, capacities);
    return l.status == LoadStatus::Success &&
           std::ranges::equal(l.nodes, weight, {}, &LoadValue::load) &&
           std::ranges::equal(l.edges, force, {}, &LoadValue::load);
}
}

int main() {
    constexpr unsigned seed = 20261219;
    std::mt19937 random(seed);
    for (int i = 0; i < 10000; ++i) {
        if (trial(random)) continue;
        std::fprintf(stderr, "D3/D4 seed=%u trial=%d\n", seed, i);
        return 1;
    }
    std::puts("D3/D4: 10000 cases passed");
}
