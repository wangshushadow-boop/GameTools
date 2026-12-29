#include <gametools/planet/drainage.hpp>
#include "vector.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>

namespace gametools::planet {

std::optional<std::vector<double>> vertex_areas(const SphereGrid& grid, double radius_m) {
    if (!std::isfinite(radius_m) || radius_m <= 0 || grid.triangles().empty()) return std::nullopt;
    const auto points = grid.directions();
    std::vector<double> areas(points.size());
    for (const auto& face : grid.triangles()) {
        const auto a = points[face[0]], b = points[face[1]], c = points[face[2]];
        const double angle = 2 * std::atan2(std::abs(detail::dot(a, detail::cross(b, c))),
                                            1 + detail::dot(a, b) + detail::dot(b, c) + detail::dot(c, a));
        const double share = angle * radius_m * radius_m / 3;
        for (auto i : face) areas[i] += share;
    }
    for (double area : areas)
        if (!std::isfinite(area) || area <= 0) return std::nullopt;
    return areas;
}

std::optional<std::vector<Flow>>
drainage(const SphereGrid& grid, std::span<const Catchment> cells, std::uint32_t outlet) {
    if (cells.size() != grid.directions().size() || outlet >= cells.size() || cells[outlet].outflow_only)
        return std::nullopt;

    // 从出口反向填洼。同高时按编号出队，只外排区的层级排在所有普通高程之后。
    constexpr std::int64_t first_layer = std::int64_t{INT32_MAX} + 1;
    using Entry = std::pair<std::int64_t, std::uint32_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    std::vector<Flow> flows(cells.size());
    std::vector<std::uint32_t> order;
    order.reserve(cells.size());
    queue.emplace(cells[outlet].height_mm, outlet);
    while (!queue.empty()) {
        const auto [level, i] = queue.top();
        queue.pop();
        const auto& cell = cells[i];
        if (cell.runoff_l < 0 || !std::isfinite(cell.area_m2) || cell.area_m2 <= 0) return std::nullopt;
        flows[i].liters = cell.runoff_l;
        flows[i].area_m2 = cell.area_m2;
        order.push_back(i);
        for (auto n : grid.neighbors(i)) {
            if (n == outlet || flows[n].downstream) continue;
            if (cell.outflow_only && !cells[n].outflow_only) return std::nullopt;
            flows[n].downstream = i;
            queue.emplace(cells[n].outflow_only ? std::max(first_layer, level + 1)
                                                : std::max<std::int64_t>(level, cells[n].height_mm), n);
        }
    }
    if (order.size() != cells.size()) return std::nullopt;

    // 下游一定先出队，逆序即可一次累加全部上游，跳过出口自身。
    for (auto i = order.size(); i > 1; --i) {
        const auto& from = flows[order[i - 1]];
        auto& total = flows[*from.downstream];
        if (from.liters > INT64_MAX - total.liters) return std::nullopt;
        total.liters += from.liters;
        total.area_m2 += from.area_m2;
        if (!std::isfinite(total.area_m2)) return std::nullopt;
    }
    return flows;
}

} // namespace gametools::planet
