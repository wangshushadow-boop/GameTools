#include <gametools/terrain/soil.hpp>
#include <algorithm>
#include <cmath>

namespace gametools::terrain {

std::optional<std::vector<double>> soil_deltas(std::span<const SoilCell> cells, SoilLimits limits) {
    for (double x : {limits.stable_grade, limits.rate_m, limits.max_step_m, limits.max_soil_m})
        if (!std::isfinite(x) || x < 0) return std::nullopt;
    if (cells.empty() || !std::isfinite(limits.min_height_m) || !std::isfinite(limits.max_height_m) ||
        limits.min_height_m > limits.max_height_m) return std::nullopt;

    struct Transfer {
        double offered_m{};
        double requested_m3{};
        double fraction{};
    };
    std::vector<Transfer> transfers(cells.size());
    // 所有请求都从同一份初态提出。不同面积的来源在坡脚按体积汇总。
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto& cell = cells[i];
        if (!std::isfinite(cell.area_m2) || cell.area_m2 <= 0 ||
            !std::isfinite(cell.height_m) || cell.height_m < limits.min_height_m ||
            cell.height_m > limits.max_height_m || !std::isfinite(cell.soil_m) ||
            cell.soil_m < 0 || cell.soil_m > limits.max_soil_m) return std::nullopt;
        if (!cell.downhill) continue;
        const auto [target, grade] = *cell.downhill;
        if (target >= cells.size() || cells[target].height_m >= cell.height_m ||
            !std::isfinite(grade) || grade <= 0) return std::nullopt;
        if (cell.protected_area || cells[target].protected_area || grade <= limits.stable_grade) continue;

        const double depth = std::min({cell.soil_m, cell.height_m - limits.min_height_m,
                                      limits.max_step_m, limits.rate_m * (grade - limits.stable_grade)});
        if (depth == 0) continue;
        const double volume = cell.area_m2 * depth;
        if (volume == 0) return std::nullopt;
        transfers[i].offered_m = depth;
        auto& total = transfers[target].requested_m3;
        total += volume;
        if (!std::isfinite(total)) return std::nullopt;
    }

    // 本轮送出的土不能腾出接收容量。一个目标只算一次接收比例，所有来源共同分担。
    std::vector<double> delta(cells.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        auto& transfer = transfers[i];
        if (transfer.requested_m3 == 0) continue;
        const auto& cell = cells[i];
        const double room = std::min(limits.max_soil_m - cell.soil_m, limits.max_height_m - cell.height_m);
        const double requested_m = transfer.requested_m3 / cell.area_m2;
        if (!std::isfinite(requested_m) || requested_m == 0) return std::nullopt;
        delta[i] = std::min(room, requested_m);
        transfer.fraction = delta[i] / requested_m;
        if (delta[i] > 0 && transfer.fraction == 0) return std::nullopt;
    }
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (transfers[i].offered_m == 0) continue;
        const double fraction = transfers[cells[i].downhill->target].fraction;
        const double sent = transfers[i].offered_m * fraction;
        if (fraction > 0 && sent == 0) return std::nullopt;
        delta[i] -= sent;
    }
    return delta;
}

} // namespace gametools::terrain
