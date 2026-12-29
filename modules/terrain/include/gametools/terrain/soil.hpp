#pragma once
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace gametools::terrain {

struct SoilDescent {
    std::size_t target; // 更低的邻点下标。
    double grade;       // 正高差除以水平距离。
};

struct SoilCell {
    double area_m2;
    double height_m; // 搬运前的地表高程，含表土。
    double soil_m;
    std::optional<SoilDescent> downhill{}; // 平地或局部最低点留空。
    bool protected_area{};                // 保护点不收也不送。
};

struct SoilLimits {
    double stable_grade;
    double rate_m;      // 每单位超额坡度提出的搬运厚度。
    double max_step_m;  // 每点单次最多送出的厚度。
    double max_soil_m;
    double min_height_m;
    double max_height_m;
};

// 按数组下标同时搬运一轮。返回各点的厚度变化（米），同量加到地表与土厚上。
// 面积须为正，初态须在限值内。无效输入或不可表示的体积返回空值。
[[nodiscard]] std::optional<std::vector<double>> soil_deltas(
    std::span<const SoilCell> cells, SoilLimits limits);

} // namespace gametools::terrain
