#include <gametools/destruction/support.hpp>
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <utility>
#include <vector>

using namespace gametools::destruction;

// 含零、上界与低 32 位相同的不同 ID。按升序列出，以便直接构造规范分组。
constexpr std::array<NodeId, 4> ids{0, 7, (NodeId{1} << 32) + 7, std::numeric_limits<NodeId>::max()};

int main() {
    unsigned cases = 0;
    unsigned checks = 0;
    for (unsigned n = 0; n <= ids.size(); ++n) {
        unsigned configurations = 1;
        for (unsigned i = 0; i < n; ++i)
            for (unsigned j = i + 1; j < n; ++j) configurations *= 3;
        for (unsigned code = 0; code < configurations; ++code) {
            std::vector<Connection> edges;
            std::vector<ConnectionId> cuts;
            std::array<unsigned, ids.size()> reach{};
            unsigned digits = code;
            for (unsigned i = 0; i < n; ++i) {
                reach[i] |= 1u << i;
                for (unsigned j = i + 1; j < n; ++j) {
                    // 每对端点按三进制枚举不存在、完好、已断三种状态。
                    const unsigned state = digits % 3;
                    digits /= 3;
                    if (!state) continue;
                    const ConnectionId id = (ConnectionId{4 * i + j - 1} << 32);
                    edges.push_back({id, ids[i], ids[j]});
                    if (state == 2) {
                        cuts.push_back(id);
                    } else {
                        reach[i] |= 1u << j;
                        reach[j] |= 1u << i;
                    }
                }
            }
            // 用 Warshall 传递闭包独立计算每个点所属的连通分量。
            for (unsigned k = 0; k < n; ++k)
                for (unsigned i = 0; i < n; ++i)
                    if (reach[i] & (1u << k)) reach[i] |= reach[k];
            for (unsigned mask = 0; mask < (1u << n); ++mask) {
                ++cases;
                std::vector<NodeId> anchors;
                std::vector<std::vector<NodeId>> expected;
                unsigned seen = 0;
                for (unsigned i = 0; i < n; ++i) {
                    if (mask & (1u << i)) anchors.push_back(ids[i]);
                    if (reach[i] & (mask | seen)) continue;
                    seen |= reach[i];
                    auto& group = expected.emplace_back();
                    for (unsigned j = 0; j < n; ++j)
                        if (reach[i] & (1u << j)) group.push_back(ids[j]);
                }
                std::vector<NodeId> nodes(ids.begin(), ids.begin() + n);
                unsigned permutation = 0;
                auto links = edges;
                auto broken = cuts;
                do {
                    const auto result = analyze_support(nodes, anchors, links, broken);
                    if (result.status != SupportStatus::Success || result.detached_groups != expected) {
                        std::cerr << "Mismatch n=" << n << " code=" << code << " anchors=" << mask
                                  << " permutation=" << permutation << '\n';
                        return 1;
                    }
                    ++checks;
                    ++permutation;
                    // 在节点的全排列之间变换边方向、顺序、固定点和断边顺序，另测重复断边。
                    std::reverse(anchors.begin(), anchors.end());
                    std::reverse(links.begin(), links.end());
                    for (auto& edge : links) std::swap(edge.a, edge.b);
                    std::reverse(broken.begin(), broken.end());
                    if (permutation == 1 && !cuts.empty()) broken.push_back(cuts.front());
                } while (std::next_permutation(nodes.begin(), nodes.end()));
            }
        }
    }
    std::cout << "Warshall cross-check: " << cases << " graph/anchor cases, " << checks << " calls passed\n";
}
