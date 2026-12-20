#pragma once
#include <gametools/voxel/edit.hpp>
#include <cstddef>
#include <optional>

namespace gametools::voxel {

// 等边单元，中心在指定格心。省略半高为球，指定半高为沿 Y 轴的有限圆柱。
struct Footprint {
    Coord center;
    std::uint32_t radius;
    std::optional<std::uint32_t> half_height{};
};

enum class FootprintStatus { Success, InvalidInput, CoordinateOverflow, LimitExceeded };

struct FootprintResult {
    FootprintStatus status;
    std::vector<Coord> cells{}; // 含边界，按 X、Y、Z 字典序排列
    std::size_t visited{};      // 在裁剪后的包围盒内检查过的格数

    bool operator==(const FootprintResult&) const = default;
};

// 只判几何范围。命中数超过上限时清空结果，保留截至首个超限格的遍历数。
[[nodiscard]] FootprintResult collect_cells(Region region, Footprint footprint, std::size_t max_cells);

} // namespace gametools::voxel
