#include <gametools/planet/sampling.hpp>
#include "vector.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace gametools::planet {

std::optional<std::vector<std::uint32_t>> weighted_order(std::span<const WeightedSite> sites) {
    std::vector<std::uint32_t> ids;
    ids.reserve(sites.size());
    std::vector<std::pair<double, std::uint32_t>> scores;
    scores.reserve(sites.size());
    for (const auto& site : sites) {
        if (!std::isfinite(site.weight) || site.weight < 0) return std::nullopt;
        ids.push_back(site.id);
        if (site.weight == 0) continue;
        // 取票号区间中点，在对数域比较 -ln(u) / weight，避免极端权重造成溢出。
        const double u = (site.ticket + 0.5) / 4294967296.0;
        scores.emplace_back(std::log(-std::log(u)) - std::log(site.weight), site.id);
    }
    std::sort(ids.begin(), ids.end());
    if (std::adjacent_find(ids.begin(), ids.end()) != ids.end()) return std::nullopt;

    std::sort(scores.begin(), scores.end());
    ids.clear();
    for (const auto& score : scores) ids.push_back(score.second);
    return ids;
}

std::optional<bool> meets_spacing(Point direction, std::span<const Point> occupied,
                                  double radius_m, double gap_m) noexcept {
    if (!std::isfinite(radius_m) || radius_m <= 0 || !std::isfinite(gap_m) ||
        gap_m < 0 || gap_m > std::numbers::pi * radius_m) return std::nullopt;
    const auto up = radial_direction(direction);
    if (!up) return std::nullopt;
    bool clear = true;
    for (const Point& point : occupied) {
        const auto other = radial_direction(point);
        if (!other) return std::nullopt;
        // 即便已发现过近点，仍须检查后续方向是否合法。
        if (clear && detail::angle(*up, *other) * radius_m < gap_m) clear = false;
    }
    return clear;
}

} // namespace gametools::planet
