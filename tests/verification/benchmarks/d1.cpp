#include "benchmark.hpp"
#include <gametools/destruction/support.hpp>
#include <array>
#include <cstddef>
#include <cstdio>
#include <span>
#include <vector>

int main() {
    using namespace gametools::destruction;
    constexpr std::size_t count = 4096;
    std::vector<NodeId> nodes;
    std::vector<Connection> edges;
    for (NodeId id = 1; id <= count; ++id) {
        nodes.push_back(id);
        if (id > 1) edges.push_back(Connection{id - 1, id - 1, id});
    }
    constexpr std::array<ConnectionId, 1> broken{1};
    constexpr std::array<NodeId, 2> endpoints{1, count};
    const std::vector<NodeId> detached(nodes.begin() + 1, nodes.end());
    std::printf("chain nodes=%zu edges=%zu broken=1 warmup=%d samples=%d\n",
                nodes.size(), edges.size(), benchmark::warmup, benchmark::samples);
    for (std::size_t n : {2u, 1u}) {
        const auto anchors = std::span<const NodeId>(endpoints).first(n);
        const auto run = [&] { return analyze_support(nodes, anchors, edges, broken); };
        const auto correct = [&](const auto& result) {
            const auto& groups = result.detached_groups;
            return result.status == SupportStatus::Success &&
                   (n == 2 ? groups.empty() : groups.size() == 1 && groups.front() == detached);
        };
        benchmark::Measurement m{};
        if (int error = benchmark::measure(m, run, correct)) return error;
        std::printf("anchors=%zu detached=%zu median_us=%.3f p95_us=%.3f new_calls=%zu temporary=%zu\n",
                    n, n == 2 ? std::size_t{0} : detached.size(), m.median_us, m.p95_us, m.allocations, m.temporary);
    }
}
