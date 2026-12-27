#include <gametools/destruction/solver.hpp>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <source_location>
#include <vector>

namespace {
void check(bool ok, std::source_location at = std::source_location::current()) {
    if (!ok) {
        std::cerr << "检查失败 " << at.file_name() << ':' << at.line() << '\n';
        std::exit(EXIT_FAILURE);
    }
}
} // namespace

int main() {
    using namespace gametools::destruction;
    std::vector<StabilityNode> nodes{{1}, {2}, {3}, {4}};
    std::vector<StabilityEdge> edges{{10, 1, 3, 0, 0}, {20, 2, 3, 0, 0}, {30, 3, 4, 0, {}}};
    std::vector<NodeLoad> loads{{1, 1, 100}, {2, 2, 100}, {3, 2, 100}, {4, 3, 100}};
    std::vector<EdgeCapacity> caps{{10, 100}, {20, 100}, {30, 100}};
    const std::vector<Anchor> both{{1, 0}, {2, 0}}, one{{1, 0}};
    StructureSolver solver(true);
    std::size_t checks = 0, load_checks = 0, folded = 0, permutations = 0;
    const auto prepare = [&](bool reuse) {
        check(solver.prepare(nodes, edges) == StabilityStatus::Success);
        check(solver.stats().reused == reuse);
    };
    // D3/D4 每次重建输入，与持有索引的 D7 比较所有明细。另用手算检查共用的传播和分载规则。
    const auto compare = [&](const std::vector<Anchor>& anchors) {
        StructureCheck expected{analyze_stability(nodes, anchors, edges)};
        check(expected.support.status == StabilityStatus::Success);
        if (expected.support.detached_groups.empty()) {
            expected.load = analyze_load(expected.support, loads, caps);
            ++load_checks;
        }
        auto actual = solver.inspect(anchors, loads, caps);
        check(actual == expected);
        check(solver.stats().passes == 1 && solver.stats().differences == 0);
        folded += solver.stats().folded;
        ++checks;
        return actual;
    };

    prepare(false);
    const auto known = compare(both);
    check(solver.stats().folded == 1 && solver.reserved_bytes() > 0);
    check(known.support.states == std::vector<StabilityState>{
        {1, true, 0, 0}, {2, true, 0, 0}, {3, true, 0, 1}, {4, true, 0, 2}});
    check(known.load == LoadResult{LoadStatus::Success,
        {{1, 4}, {2, 4}, {3, 5}, {4, 3}}, {{10, 3}, {20, 2}, {30, 3}}});
    // 24 种节点次序 × 6 种接头次序。属性表单独置乱，检查命中和重建后的结果。
    do {
        do {
            prepare(permutations == 0);
            ++permutations;
            check(compare(both) == known);
            prepare(true);
            std::ranges::rotate(loads, loads.begin() + 1);
            std::ranges::reverse(caps);
            check(compare(both) == known);
            compare(one);
            compare({{2, 3}, {1, 1}});
            check(compare({}).load.status == LoadStatus::InvalidInput);
        } while (std::ranges::next_permutation(edges, {}, &StabilityEdge::id).found);
    } while (std::ranges::next_permutation(nodes, {}, &StabilityNode::id).found);

    check(permutations == 144);
    std::ranges::sort(loads, {}, &NodeLoad::node);
    std::ranges::sort(caps, {}, &EdgeCapacity::edge);
    prepare(false);
    loads.front().weight = std::numeric_limits<std::uint64_t>::max();
    check(compare(both).load.status == LoadStatus::Overflow);
    loads.front().weight = 1;
    auto duplicate = loads;
    duplicate.back() = duplicate.front();
    check(solver.inspect(both, duplicate, caps) == StructureCheck{{StabilityStatus::InvalidInput}});
    check(solver.inspect(both, loads, {}) == StructureCheck{{StabilityStatus::MissingReference}});
    caps.back().capacity = 2;
    check(compare(both).load.overloaded_edges == std::vector<ConnectionId>{30});
    check(solver.collapse(both, loads, caps, {}, {}, 1) == CollapsePlan{CollapseStatus::Incomplete});
    check(solver.stats().passes == 1 && solver.stats().differences == 0);
    const auto cascade = solver.collapse(both, loads, caps, {}, {}, 2);
    check(cascade == CollapsePlan{CollapseStatus::Success, {}, {},
        {{{}, {}, {}, {30}}, {{}, {{4}}}}, {1, 2, 3}});
    check(solver.stats().passes == 2 && solver.stats().differences == 0);
    caps.back().capacity = 100;
    loads.front().capacity = 1;
    const auto revoked = solver.collapse(one, loads, caps, {}, {}, 2);
    check(revoked == CollapsePlan{CollapseStatus::Success, {}, {},
        {{{}, {}, {1}, {}, {1}}, {{}, {{1, 2, 3, 4}}}}});
    check(solver.stats().passes == 2 && solver.stats().differences == 0);
    loads.front().capacity = 100;
    check(compare(both) == known);

    edges.back().a_to_b = 1;
    prepare(false);
    check(compare(both).support.detached_groups == std::vector<std::vector<NodeId>>{{4}});
    check(compare({{1, 1}}).load.status == LoadStatus::Success);
    edges.back().a = 1;
    prepare(false);
    compare({{1, 1}});
    nodes.back().attachment = true;
    prepare(false);
    check(solver.inspect(std::vector<Anchor>{{4, 1}}, loads, caps).support.status == StabilityStatus::InvalidInput);
    compare(one);
    edges.push_back({40, 1, 3, 0, 0});
    caps.push_back({40, 100});
    prepare(false);
    compare({{1, 2}});
    edges.back().b = 2;
    prepare(false);
    compare({{2, 2}});

    // 准备失败后，历史图不得可用，恢复旧输入也必须重建。
    for (const auto bad : {StabilityStatus::InvalidInput, StabilityStatus::MissingReference}) {
        edges.back().b = bad == StabilityStatus::InvalidInput ? 1 : 99;
        check(solver.prepare(nodes, edges) == bad && !solver.stats().reused);
        check(solver.inspect(both, loads, caps) == StructureCheck{{bad}});
        check(solver.collapse(both, loads, caps, {}, {}, 3) == CollapsePlan{
            bad == StabilityStatus::InvalidInput ? CollapseStatus::InvalidInput : CollapseStatus::MissingReference});
        check(solver.stats().passes == 0);
        edges.back().b = 2;
        prepare(false);
        compare(both);
    }
    std::cout << "D7 permutations=" << permutations << " D3_checks=" << checks
              << " D4_checks=" << load_checks << " folded=" << folded
              << " differences=0 invalidation=ok cascade=ok\n";
}
