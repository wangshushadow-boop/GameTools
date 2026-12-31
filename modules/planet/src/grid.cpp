#include <gametools/planet/grid.hpp>
#include "vector.hpp"
#include <algorithm>
#include <limits>
#include <numbers>
#include <unordered_map>

namespace gametools::planet {
namespace {

std::vector<Triangle> subdivide(std::span<const Triangle> faces, std::vector<Point>& directions) {
    // 顶点编号只取决于面和边的遍历顺序，哈希表只用于共边去重。
    std::unordered_map<std::uint64_t, std::uint32_t> midpoints;
    midpoints.reserve(faces.size() * 3 / 2);
    const auto midpoint = [&](std::uint32_t a, std::uint32_t b) {
        const auto key = (std::uint64_t{std::min(a, b)} << 32) | std::max(a, b);
        const auto [it, inserted] = midpoints.try_emplace(key, static_cast<std::uint32_t>(directions.size()));
        if (inserted) directions.push_back(*radial_direction(detail::add(directions[a], directions[b])));
        return it->second;
    };

    std::vector<Triangle> children;
    children.reserve(faces.size() * 4);
    for (const auto& [a, b, c] : faces) {
        const auto ab = midpoint(a, b);
        const auto bc = midpoint(b, c);
        const auto ca = midpoint(c, a);
        children.push_back({a, ab, ca});
        children.push_back({b, bc, ab});
        children.push_back({c, ca, bc});
        children.push_back({ab, bc, ca});
    }
    return children;
}

} // namespace

std::optional<SphereGrid> SphereGrid::build(unsigned subdivisions) {
    if (subdivisions > max_subdivisions) return std::nullopt;

    SphereGrid grid;
    constexpr double t = std::numbers::phi;
    grid.directions_ = {{-1,t,0}, {1,t,0}, {-1,-t,0}, {1,-t,0},
                        {0,-1,t}, {0,1,t}, {0,-1,-t}, {0,1,-t},
                        {t,0,-1}, {t,0,1}, {-t,0,-1}, {-t,0,1}};
    grid.directions_.reserve((std::size_t{10} << (2 * subdivisions)) + 2);
    for (auto& point : grid.directions_) point = *radial_direction(point);

    grid.levels_.push_back({
        {0,11,5}, {0,5,1}, {0,1,7}, {0,7,10}, {0,10,11},
        {1,5,9}, {5,11,4}, {11,10,2}, {10,7,6}, {7,1,8},
        {3,9,4}, {3,4,2}, {3,2,6}, {3,6,8}, {3,8,9},
        {4,9,5}, {2,4,11}, {6,2,10}, {8,6,7}, {9,8,1}
    });
    for (unsigned i = 0; i < subdivisions; ++i) {
        grid.levels_.push_back(subdivide(grid.levels_.back(), grid.directions_));
    }

    // 闭合网格的共边在相邻两面方向相反，逐面记录出边即得双向邻接。
    grid.rings_.resize(grid.directions_.size());
    double longest_squared = 0;
    for (const auto& face : grid.triangles()) {
        for (int i = 0; i < 3; ++i) {
            const auto a = face[i], b = face[(i + 1) % 3];
            auto& ring = grid.rings_[a];
            ring.vertices[ring.count++] = b;
            if (a < b) {
                const auto delta = detail::subtract(grid.directions_[a], grid.directions_[b]);
                longest_squared = std::max(longest_squared, detail::dot(delta, delta));
            }
        }
    }
    grid.max_chord_ = std::sqrt(longest_squared);
    for (auto& ring : grid.rings_) {
        std::sort(ring.vertices.begin(), ring.vertices.begin() + ring.count);
    }
    return grid;
}

std::span<const Triangle> SphereGrid::triangles() const noexcept {
    if (levels_.empty()) return {};
    return levels_.back();
}

std::span<const std::uint32_t> SphereGrid::neighbors(std::size_t vertex) const noexcept {
    if (vertex >= rings_.size()) return {};
    const auto& ring = rings_[vertex];
    return {ring.vertices.data(), ring.count};
}

std::optional<GridSample> SphereGrid::locate(Point direction) const noexcept {
    using namespace detail;
    const auto u = radial_direction(direction);
    if (!u || levels_.empty()) return std::nullopt;
    constexpr double slack = 16 * std::numeric_limits<double>::epsilon();
    GridSample sample{};
    std::uint32_t first = 0, end = 20;
    for (const auto& level : levels_) {
        std::uint32_t i = first;
        for (; i < end; ++i) {
            // 有向面积判定方向是否在面内，归一化后即为径向投影的重心坐标。
            const auto& face = level[i];
            const Point a = subtract(directions_[face[0]], *u);
            const Point b = subtract(directions_[face[1]], *u);
            const Point c = subtract(directions_[face[2]], *u);
            const double x = dot(*u, cross(b, c));
            const double y = dot(*u, cross(c, a));
            const double z = dot(*u, cross(a, b));
            if (x < -slack || y < -slack || z < -slack) continue;
            sample = {i, {std::max(x, 0.), std::max(y, 0.), std::max(z, 0.)}};
            break;
        }
        if (i == end) return std::nullopt;
        // 同一父面的四个子面连续存放，查询不扫描整张细分网。
        first = i * 4;
        end = first + 4;
    }
    auto& weights = sample.weights;
    weights = scale(weights, 1. / (weights[0] + weights[1] + weights[2]));
    return sample;
}

} // namespace gametools::planet
