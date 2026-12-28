#include <gametools/math/grid.hpp>
#include <cmath>
#include <utility>

namespace gametools::math {
namespace {

// 用实际格面到原端点的距离复核，避免先加余量再除以边长的舍入漏掉相切块。
std::optional<std::int64_t> last_key(double point, double edge, double margin) noexcept {
    const double scaled = (point + margin) / edge;
    // 保证键及相邻格面可用 double 区分，且转整数、求差和枚举自增都安全。
    if (!(std::abs(scaled) < 0x1p52)) return std::nullopt;
    auto key = static_cast<std::int64_t>(std::floor(scaled));
    if (static_cast<double>(key) * edge - point > margin) --key;
    else if (static_cast<double>(key + 1) * edge - point <= margin) ++key;
    if (!std::isfinite(static_cast<double>(key + 1) * edge)) return std::nullopt;
    return key;
}

} // namespace

std::optional<GridRange> grid_range(const Aabb& bounds, double edge, double margin) noexcept {
    if (!bounds.valid() || !std::isfinite(edge) || edge <= 0 ||
        !std::isfinite(margin) || margin < 0) return std::nullopt;
    GridRange result;
    for (int d = 0; d < 3; ++d) {
        // 反向取最大键，等价于 ceil((min - margin) / edge) - 1，相切时保留左块。
        const auto reversed = last_key(-bounds.min[d], edge, margin);
        const auto last = last_key(bounds.max[d], edge, margin);
        if (!reversed || !last) return std::nullopt;
        result.min[d] = -*reversed - 1;
        result.max[d] = *last;
    }
    return result;
}

bool query_grid_sphere(std::array<double, 3> center, double radius, double edge,
                       std::size_t max_candidates, std::vector<GridHit>& hits) {
    if (!std::isfinite(radius) || radius < 0) return false;
    const double squared = radius * radius;
    if (radius > 0 && !std::isnormal(squared)) return false;
    const auto range = grid_range({center, center}, edge, radius);
    if (!range) return false;

    std::size_t count = 1;
    for (int d = 0; d < 3; ++d) {
        const auto width = range->max[d] - range->min[d] + 1;
        if (std::cmp_greater(width, max_candidates / count)) return false;
        count *= static_cast<std::size_t>(width);
    }
    if (count > hits.max_size()) return false;
    hits.reserve(count);
    hits.clear();
    for (auto x = range->min[0]; x <= range->max[0]; ++x)
        for (auto y = range->min[1]; y <= range->max[1]; ++y)
            for (auto z = range->min[2]; z <= range->max[2]; ++z) {
                const GridKey key{x, y, z};
                Aabb box;
                for (int d = 0; d < 3; ++d) {
                    box.min[d] = static_cast<double>(key[d]) * edge;
                    box.max[d] = static_cast<double>(key[d] + 1) * edge;
                }
                const double distance = box.distance_squared(center);
                if (distance <= squared) hits.push_back({key, distance});
            }
    return true;
}

} // namespace gametools::math
