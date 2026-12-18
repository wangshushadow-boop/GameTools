#include <gametools/destruction/support.hpp>
#include <vector>

int main() {
    using namespace gametools::destruction;
    const NodeId nodes[]{10, 20, 30, 40};
    const NodeId anchors[]{10, 40};
    const Connection connections[]{{1, 10, 20}, {2, 20, 30}, {3, 30, 40}};
    const ConnectionId broken[]{1, 3};

    const auto result = analyze_support(nodes, anchors, connections, broken);
    return result.status == SupportStatus::Success && result.detached_groups.size() == 1 &&
           result.detached_groups.front() == std::vector<NodeId>{20, 30} ? 0 : 1;
}
