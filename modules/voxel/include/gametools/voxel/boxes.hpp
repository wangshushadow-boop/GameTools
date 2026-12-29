#pragma once
#include <gametools/voxel/edit.hpp>
#include <cstddef>
#include <cstdint>

namespace gametools::voxel {

struct MaterialBox {
    Region cells;
    MaterialId material;

    bool operator==(const MaterialBox&) const = default;
};

// 在单个区域内回填互不相交的实心盒。未覆盖格为空，越界、重叠、零材料或超预算均拒绝。
[[nodiscard]] std::optional<std::vector<MaterialId>> rasterize_boxes(
    Region region, std::span<const MaterialBox> boxes, std::size_t max_cells);

// 在完整材料数组中清空一个正尺寸子盒，返回实际清除的实心格数。越界或输入非法时不写入。
[[nodiscard]] std::optional<std::size_t> clear_box(
    Region region, std::span<MaterialId> materials, Region box) noexcept;

// 输入必须覆盖完整区域。按首格下标递增输出，依次沿 X、Y、Z 扩展同材质实心盒。
[[nodiscard]] std::optional<std::vector<MaterialBox>> merge_material_boxes(
    Region region, std::span<const MaterialId> materials);

// 单材质区域只记录占据。按 X 最快的顺序从最低位排起，末字未使用的高位必须为零。
struct PackedSolid {
    Region region{};
    std::vector<std::uint64_t> words;

    [[nodiscard]] bool valid(std::size_t max_cells) const noexcept;
    bool operator==(const PackedSolid&) const = default;
};

// 互不重叠的实心盒与占据位图无损互转。空列表表示全空，合并顺序同 merge_material_boxes。
[[nodiscard]] std::optional<PackedSolid> pack_solid(
    Region region, std::span<const Region> boxes, std::size_t max_cells);
[[nodiscard]] std::optional<std::vector<Region>> unpack_solid(
    const PackedSolid& solid, std::size_t max_cells);

// 所有刀盒必须在区域内。允许重叠，返回实际清除格数，校验失败时原位图保持不变。
[[nodiscard]] std::optional<std::size_t> erase_solid(
    PackedSolid& solid, std::span<const Region> cutters, std::size_t max_cells) noexcept;

// 用单盒成本与体素总成本比较，相等时选盒。除法避免盒数乘单价溢出。
[[nodiscard]] constexpr bool prefer_voxels(
    std::size_t box_count, std::size_t box_bytes, std::size_t voxel_bytes) noexcept {
    return box_bytes && box_count > voxel_bytes / box_bytes;
}

} // namespace gametools::voxel
