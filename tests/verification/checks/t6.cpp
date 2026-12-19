#include <gametools/building/batch.hpp>
#include <gametools/destruction/collapse.hpp>
#include <gametools/destruction/topology.hpp>
#include <gametools/voxel/components.hpp>
#include <gametools/voxel/footprint.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <random>

namespace {
using namespace gametools::destruction;
using namespace gametools::building;
using namespace gametools::voxel;

// 两个 16 格环，每轮改变环间桥的有无与端点。每个快照反复尝试断边、修复、换锚。
// 以下均为试算，不提交移交，保留同一拓扑作为多次拆除预览的基础。
bool compare(std::uint64_t version, std::mt19937& random, SupportWorkspace& work) {
    std::vector<StabilityNode> nodes;
    std::vector<NodeId> ids;
    std::vector<NodeLoad> loads;
    std::vector<Connection> links;
    std::vector<StabilityEdge> edges;
    std::vector<EdgeCapacity> capacities;
    const auto link = [&](NodeId a, NodeId b) {
        const auto id = links.size();
        links.push_back({id, a, b});
        edges.push_back({id, a, b, 0, 0});
        capacities.push_back({id, 100});
    };
    for (NodeId i = 0; i < 32; ++i) {
        nodes.push_back({i});
        ids.push_back(i);
        loads.push_back({i, 1, 100});
        link(i, (i / 16) * 16 + (i + 1) % 16);
    }
    if (version % 2) link(random() % 16, 16 + random() % 16);
    const auto index = SupportTopology::build(version, ids, links);
    if (!index || index->analyze(version + 1, {}, {}, work).status != SupportStatus::InvalidInput) return false;
    std::vector<ConnectionId> broken;
    for (int step = 0; step < 32; ++step) {
        ConnectionId id = random() % links.size();
        if (!std::erase(broken, id)) broken.push_back(id);
        const std::array<NodeId, 2> anchors{random() % 16, 16 + random() % 16};
        const auto active = std::span(anchors).first(step % 3);
        std::vector<Anchor> sources;
        for (auto a : active) sources.push_back({a, 0});
        const auto full = analyze_support(ids, active, links, broken);
        const auto cached = index->analyze(version, active, broken, work);
        const auto stable = analyze_stability(nodes, sources, edges, broken);
        const auto plan = plan_collapse(nodes, sources, edges, loads, capacities, {}, broken, 1);
        std::vector<NodeId> kept;
        for (auto state : stable.states) if (state.reachable) kept.push_back(state.node);
        std::ranges::reverse(edges);
        std::ranges::reverse(nodes);
        std::ranges::reverse(broken);
        const bool same = plan == plan_collapse(nodes, sources, edges, loads, capacities, {}, broken, 1);
        if (full.status != SupportStatus::Success || cached.status != SupportStatus::Success ||
            cached.detached_groups != full.detached_groups || stable.status != StabilityStatus::Success ||
            stable.detached_groups != full.detached_groups || plan.status != CollapseStatus::Success ||
            plan.remaining != kept || !same ||
            (full.detached_groups.empty() ? !plan.rounds.empty() :
                plan.rounds.size() != 1 || plan.rounds[0].detached_groups != full.detached_groups)) {
            std::fprintf(stderr, "step=%d edge=%llu\n", step, static_cast<unsigned long long>(id));
            return false;
        }
    }
    return true;
}

// 跨块 33 格桥面两端分别接地基。用逐格图与 V3 压缩后的支撑图核对脱落成员。
bool breach(std::mt19937& random, SupportWorkspace& work) {
    constexpr Region region{{-16, 0, 0}, {33, 1, 1}};
    std::array<MaterialId, 33> cells;
    cells.fill(1);
    std::vector<BatchPart> parts;
    for (NodeId i = 0; i < cells.size(); ++i) parts.push_back({i, {i}, {}, i == 0 || i == 32});
    const auto batch = plan_batch(parts, {}, {}, {});
    if (batch.status != BatchStatus::Success || batch.parts.size() != cells.size()) return false;
    std::vector<CellEdit> edits;
    for (int shot = 0; shot < 3; ++shot) {
        const Footprint sphere{{static_cast<int>(random() % 33) - 16, 0, 0},
                               static_cast<std::uint32_t>(random() % 3)};
        const auto hits = collect_cells(region, sphere, cells.size());
        if (hits.status != FootprintStatus::Success) return false;
        for (auto cell : hits.cells) edits.push_back({cell, 0});
    }
    const auto first = apply_edits(region, cells, edits, 16);
    const auto replay = apply_edits(region, cells, edits, 16);
    if (first.status != EditStatus::Success || replay.status != EditStatus::Success ||
        !replay.changes.empty() || !replay.chunks.refresh.empty()) return false;
    const auto pieces = label_components(region, cells, RegionCoverage::Complete);
    if (pieces.status != ComponentStatus::Success) return false;
    std::vector<NodeId> ids, anchors, labels, feet;
    std::vector<Connection> links;
    for (const auto& part : batch.parts) {
        const auto i = part.local_id;
        if (!cells[i]) continue;
        ids.push_back(i);
        if (i && cells[i - 1]) links.push_back({i, i - 1, i});
        if (part.anchored) {
            anchors.push_back(i);
            feet.push_back(pieces.labels[i]);
        }
    }
    for (NodeId i = 1; i <= pieces.sizes.size(); ++i) labels.push_back(i);
    const auto graph = SupportTopology::build(1, labels, {});
    if (!graph) return false;
    const auto reduced = graph->analyze(1, feet, {}, work);
    const auto reference = analyze_support(ids, anchors, links);
    std::vector<std::vector<NodeId>> groups;
    for (const auto& group : reduced.detached_groups) {
        if (group.size() != 1) return false;
        auto& members = groups.emplace_back();
        for (auto i : ids) if (pieces.labels[i] == group.front()) members.push_back(i);
    }
    return reduced.status == SupportStatus::Success && reference.status == SupportStatus::Success &&
           groups == reference.detached_groups && ids.size() + first.changes.size() == batch.parts.size();
}
}

int main() {
    SupportWorkspace work;
    for (unsigned version = 0; version < 256; ++version) {
        const auto seed = 20261219u + version;
        std::mt19937 random(seed);
        if (compare(version, random, work) && breach(random, work)) continue;
        std::fprintf(stderr, "T6 seed=%u version=%u\n", seed, version);
        return 1;
    }
    std::puts("T6: 8192 graph snapshots and 256 bridge edits passed");
}
