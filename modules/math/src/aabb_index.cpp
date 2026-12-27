#include <gametools/math/aabb_index.hpp>
#include <algorithm>
#include <numeric>
#include <utility>

namespace gametools::math {

AabbIndex::AabbIndex(std::vector<Aabb> boxes) : boxes_(std::move(boxes)) {
    if (boxes_.size() > INT32_MAX) return;
    const auto count = static_cast<std::int32_t>(boxes_.size());
    order_.reserve(count);
    for (std::int32_t i = 0; i < count; ++i)
        if (boxes_[i].valid()) order_.push_back(i);
    if (!order_.empty()) build(0, static_cast<std::int32_t>(order_.size()));
}

void AabbIndex::build(std::int32_t begin, std::int32_t end) {
    Aabb bounds = boxes_[order_[begin]];
    for (auto i = begin + 1; i < end; ++i) {
        const auto& box = boxes_[order_[i]];
        for (int d = 0; d < 3; ++d) {
            bounds.min[d] = std::min(bounds.min[d], box.min[d]);
            bounds.max[d] = std::max(bounds.max[d], box.max[d]);
        }
    }
    const auto node = nodes_.size();
    nodes_.push_back({bounds, begin, end, 0});
    if (end - begin > 8) {
        // 沿最宽轴按中心中位数切分。即使所有中心重合，两棵子树也按数量平分。
        const auto half_width = [&](int d) { return bounds.max[d] * .5 - bounds.min[d] * .5; };
        int axis = half_width(0) > half_width(1) ? 0 : 1;
        if (half_width(2) >= half_width(axis)) axis = 2;
        const auto center = [&](const Aabb& box) { return std::midpoint(box.min[axis], box.max[axis]); };
        const auto mid = std::midpoint(begin, end);
        std::nth_element(order_.begin() + begin, order_.begin() + mid, order_.begin() + end,
                         [&](auto a, auto b) { return center(boxes_[a]) < center(boxes_[b]); });
        build(begin, mid);
        build(mid, end);
    }
    nodes_[node].next = nodes_.size();
}

void AabbIndex::find(const Aabb& query, std::vector<std::int32_t>& hits, std::int32_t before) const {
    hits.clear();
    if (before <= 0 || !query.valid()) return;
    // 先序存储，next 指向整棵子树之后。不相交时直接跳过，查询无需另建栈。
    for (std::size_t i = 0; i < nodes_.size();) {
        const auto& node = nodes_[i++];
        if (!query.intersects_valid(node.bounds)) {
            i = node.next;
        } else if (i == node.next) {
            for (auto j = node.begin; j < node.end; ++j) {
                const auto id = order_[j];
                if (id < before && query.intersects_valid(boxes_[id])) hits.push_back(id);
            }
        }
    }
    std::sort(hits.begin(), hits.end());
}

std::optional<Aabb> AabbIndex::region() const noexcept {
    if (nodes_.empty()) return std::nullopt;
    return nodes_.front().bounds;
}

std::size_t AabbIndex::reserved_bytes() const noexcept {
    return boxes_.capacity() * sizeof(Aabb) + order_.capacity() * sizeof(std::int32_t) + nodes_.capacity() * sizeof(Node);
}

} // namespace gametools::math
