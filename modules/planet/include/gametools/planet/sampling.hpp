#pragma once
#include <gametools/planet/sphere.hpp>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gametools::planet {

struct WeightedSite {
    std::uint32_t id;
    std::uint32_t ticket;
    double weight;
};

// 由调用方给出独立票号。零权跳过，等分按编号升序。重复编号或负、非有限权重无效。
[[nodiscard]] std::optional<std::vector<std::uint32_t>>
weighted_order(std::span<const WeightedSite> sites);

// 所有方向的基准球短弧均不小于间距时返回真。非法方向、半径或间距返回空值。
[[nodiscard]] std::optional<bool> meets_spacing(Point direction, std::span<const Point> occupied,
                                              double radius_m, double gap_m) noexcept;

} // namespace gametools::planet
