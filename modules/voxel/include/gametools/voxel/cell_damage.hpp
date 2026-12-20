#pragma once
#include <gametools/voxel/components.hpp>

namespace gametools::voxel {

struct MaterialDurability {
    MaterialId material;
    std::uint32_t maximum;
    bool operator==(const MaterialDurability&) const = default;
};

struct CellScar {
    Coord cell;
    MaterialId material;
    std::uint32_t current; // 仅保存未清空且未修满的格子。
    bool operator==(const CellScar&) const = default;
};

struct CellDamageView {
    Region region;
    std::span<const MaterialId> materials;
    std::span<const MaterialDurability> rules;
    std::span<const CellScar> scars;
    RegionCoverage coverage;
};

struct CellTarget {
    Coord cell;
    MaterialId material;
    std::uint32_t current, maximum;
    bool operator==(const CellTarget&) const = default;
};

struct CellResolution {
    Coord cell;
    MaterialId material;
    std::uint32_t before, after;
    bool operator==(const CellResolution&) const = default;
};

enum class CellDamageStatus {
    Success, InvalidInput, IncompleteData, CoordinateOverflow, OutOfBounds, UnknownMaterial, SnapshotMismatch
};

struct CellTargets {
    CellDamageStatus status;
    std::vector<CellTarget> targets{};
    bool operator==(const CellTargets&) const = default;
};

struct CellDamagePlan {
    CellDamageStatus status;
    std::vector<CellScar> writes{};
    std::vector<Coord> removals{}; // 只移除原先已存在的伤痕
    std::vector<CellEdit> edits{}; // 仅归零格产生清除指令
    bool operator==(const CellDamagePlan&) const = default;
};

// 收集受击实心格，每格一个目标，重复坐标合并。按坐标字典序返回。
[[nodiscard]] CellTargets collect_cell_targets(CellDamageView view, std::span<const Coord> cells);

// 调用方逐格结算后传入，每格至多一条结果。只读复核快照，整批失败不返回部分差量。
[[nodiscard]] CellDamagePlan plan_cell_changes(CellDamageView view, std::span<const CellResolution> resolutions);

} // namespace gametools::voxel
