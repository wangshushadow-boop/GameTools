#include <gametools/terrain/hydrology.hpp>
#include <gametools/terrain/field.hpp>
#include <algorithm>
#include <cmath>

namespace gametools::terrain {

std::optional<double> river_incision(double runoff_ratio, double grade, RiverChannel channel) noexcept {
    for (double x : {runoff_ratio, channel.base_depth_m, channel.max_depth_m, channel.erosion_m})
        if (!std::isfinite(x) || x < 0) return std::nullopt;
    if (!std::isfinite(grade) || channel.base_depth_m > channel.max_depth_m ||
        !std::isfinite(channel.runoff_exponent) || channel.runoff_exponent <= 0 ||
        !std::isfinite(channel.grade_exponent) || channel.grade_exponent <= 0) return std::nullopt;
    if (runoff_ratio < 1) return 0;
    if (grade <= 0 || channel.erosion_m == 0 || channel.base_depth_m == channel.max_depth_m)
        return channel.base_depth_m;

    const double cut = channel.erosion_m * std::pow(runoff_ratio, channel.runoff_exponent) *
                       std::pow(grade, channel.grade_exponent);
    if (!std::isfinite(cut)) return std::nullopt;
    return std::min(channel.max_depth_m, channel.base_depth_m + cut);
}

std::optional<Wetness> topographic_wetness(
    double area_m2, double catchment_m2, double grade, WetnessRange range) noexcept {
    if (!std::isfinite(area_m2) || area_m2 <= 0 || !std::isfinite(catchment_m2) ||
        catchment_m2 < area_m2 || !std::isfinite(grade) || grade < 0 ||
        !std::isfinite(range.min_grade) || range.min_grade <= 0 ||
        !std::isfinite(range.dry_index) || !std::isfinite(range.wet_index) ||
        range.dry_index >= range.wet_index || !std::isfinite(range.wet_index - range.dry_index))
        return std::nullopt;

    // 以 sqrt(A) 近似等高线长度。分开取对数，避免极小坡度下的商溢出。
    const double index = std::log(catchment_m2) - .5 * std::log(area_m2) -
                         std::log(std::max(grade, range.min_grade));
    if (index <= range.dry_index) return Wetness{index, 0};
    if (index >= range.wet_index) return Wetness{index, 1};
    const auto weight = falloff(range.wet_index - index, range.wet_index - range.dry_index);
    if (!weight) return std::nullopt;
    return Wetness{index, *weight};
}

} // namespace gametools::terrain
