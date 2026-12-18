#pragma once
#include <gametools/voxel/edit.hpp>
#include <cstddef>

namespace gametools::voxel {

// 由调用方确认整个构件的数据已齐备，缺块时即使数组已分配也应传 Incomplete。
enum class RegionCoverage { Incomplete, Complete };

enum class ComponentStatus {
    Success,
    InvalidInput,       // 尺寸非法、体积溢出或材料数组过长
    IncompleteData,     // 构件数据不完整或材料数组过短
    CoordinateOverflow  // 区域末端超出坐标范围
};

struct ComponentResult {
    ComponentStatus status;
    std::vector<std::size_t> labels{}; // 与材料数组一一对应，空格为 0
    std::vector<std::size_t> sizes{};  // 第 k 片的格数为 sizes[k - 1]

    bool operator==(const ComponentResult&) const = default;
};

// 只读标记当前构件中所有非零材料的六面连通片。按各片最小线性下标从 1 编号。
// 标签仅在本次结果中有效。失败时不返回部分标签或片大小。
[[nodiscard]] ComponentResult label_components(Region region, std::span<const MaterialId> materials,
                                               RegionCoverage coverage);

} // namespace gametools::voxel
