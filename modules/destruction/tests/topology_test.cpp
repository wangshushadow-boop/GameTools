#include <gametools/destruction/topology.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace gametools::destruction;
void check(bool ok, int line) {
    if (ok) return;
    std::fprintf(stderr, "索引结果错误，第 %d 行\n", line);
    std::exit(1);
}
}

int main() {
    SupportWorkspace work;
    const NodeId ids[]{UINT64_MAX, 7, 3, 0};
    const Connection links[]{{8, 7, 3}, {0, 3, 7}, {4, 7, UINT64_MAX}, {UINT64_MAX, 0, 3}};
    const auto graph = SupportTopology::build(0, ids, links);
    check(graph.has_value() && graph->reserved_bytes() > 0, __LINE__);
    for (unsigned a = 0; a < 16; ++a) {
        for (unsigned b = 0; b < 16; ++b) {
            std::vector<NodeId> anchors;
            std::vector<ConnectionId> broken;
            for (int i = 0; i < 4; ++i) {
                if (a & (1u << i)) anchors.push_back(ids[i]);
                if (b & (1u << i)) broken.push_back(links[i].id);
            }
            if (!anchors.empty()) anchors.push_back(anchors.front());
            if (!broken.empty()) broken.push_back(broken.front());
            const auto expected = analyze_support(ids, anchors, links, broken);
            const auto got = graph->analyze(0, anchors, broken, work);
            check(got.status == SupportStatus::Success && got.detached_groups == expected.detached_groups, __LINE__);
        }
    }
    const auto before = work.reserved_bytes();
    const NodeId unknown[]{0, 5};
    for (const auto& bad : {graph->analyze(1, ids, {}, work), graph->analyze(0, unknown, {}, work),
                            graph->analyze(0, {}, unknown, work)}) {
        check(bad.status == SupportStatus::InvalidInput && bad.detached_groups.empty(), __LINE__);
    }
    // 拒绝前已处理过有效锚点或断边，下一次查询仍应得到完整分组。
    const std::vector<std::vector<NodeId>> all{{0, 3, 7, UINT64_MAX}};
    check(graph->analyze(0, {}, {}, work).detached_groups == all && work.reserved_bytes() == before, __LINE__);
    const NodeId duplicates[]{1, 1};
    check(!SupportTopology::build(1, duplicates, {}), __LINE__);
    const Connection bad_links[]{{1, 0, 7}, {1, 0, 3}};
    check(!SupportTopology::build(1, ids, bad_links), __LINE__);
    for (const auto& bad : {Connection{2, 0, 9}, Connection{2, 7, 7}})
        check(!SupportTopology::build(1, ids, std::span(&bad, 1)), __LINE__);
    const auto empty = SupportTopology::build(1, {}, {});
    check(empty && empty->analyze(1, {}, {}, work).status == SupportStatus::Success, __LINE__);
}
