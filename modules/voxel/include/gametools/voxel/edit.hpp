#pragma once
#include <gametools/voxel/chunk.hpp>

namespace gametools::voxel {

using MaterialId = std::uint32_t; // 0 为空，其余编号由调用方定义。

// origin 是最小单元坐标，extent 是三轴单元数。材料数组按 X 最快、Z 最慢排列。
struct Region {
    Coord origin;
    Coord extent;

    bool operator==(const Region&) const = default;
};

struct CellEdit {
    Coord cell;
    MaterialId material;

    bool operator==(const CellEdit&) const = default;
};

struct CellChange {
    Coord cell;
    MaterialId before;
    MaterialId after;

    bool operator==(const CellChange&) const = default;
};

enum class EditStatus {
    Success,
    InvalidInput,       // 块长或区域尺寸非法，或材料数组长度不匹配
    OutOfBounds,        // 请求超出区域
    ConflictingWrites,  // 同一单元有不同的目标材料
    CoordinateOverflow  // 区域末端或刷新所需的面邻格坐标溢出
};

struct EditResult {
    EditStatus status;
    std::vector<CellChange> changes{}; // 只含实际变化，按单元坐标字典序排列
    ChunkUpdates chunks{};

    bool operator==(const EditResult&) const = default;
};

// 只读预览。相同写入合并，整批拒绝时差量和块集合均为空。
[[nodiscard]] EditResult plan_edits(Region region, std::span<const MaterialId> materials,
                                    std::span<const CellEdit> edits, std::int64_t chunk_size);

// 根据当前材料重新计算，仅在整批成功后写入调用方数组。
[[nodiscard]] EditResult apply_edits(Region region, std::span<MaterialId> materials,
                                     std::span<const CellEdit> edits, std::int64_t chunk_size);

} // namespace gametools::voxel
