#pragma once
#include <gametools/voxel/edit.hpp>
#include <cstddef>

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

} // namespace gametools::voxel
