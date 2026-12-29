#pragma once
#include <optional>

namespace gametools::terrain {

struct RiverChannel {
    double base_depth_m;
    double max_depth_m;
    double erosion_m; // 非负。以下两个指数均为正。
    double runoff_exponent;
    double grade_exponent;
};

// 汇水量与成河阈值之比小于 1 时不切河槽。坡降取真实高差除以边长，逆坡按零计。
// 返回河段中心目标深度（米）。横断面、交汇与实际可切深度由调用方处理。
[[nodiscard]] std::optional<double> river_incision(
    double runoff_ratio, double grade, RiverChannel channel) noexcept;

struct WetnessRange {
    double min_grade; // 平地计算时的正坡度下限。
    double dry_index;
    double wet_index;
};

struct Wetness {
    double index;  // 地形湿度指数 TWI。
    double weight; // 阈值间平滑映射到 [0, 1] 的相对湿润度。
};

// 累计汇水面积含本地。坡度用下切前的非负区域坡度，雨量与岸带另行混合。
[[nodiscard]] std::optional<Wetness> topographic_wetness(
    double area_m2, double catchment_m2, double grade, WetnessRange range) noexcept;

} // namespace gametools::terrain
