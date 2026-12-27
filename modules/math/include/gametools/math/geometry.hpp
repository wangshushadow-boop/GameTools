#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace gametools::math {

// 所有坐标和长度使用相同的坐标系和单位。三轴均为闭区间，允许面、线和点。
struct Aabb {
    std::array<double, 3> min{}, max{};

    [[nodiscard]] Aabb expanded(double margin) const noexcept {
        return {{min[0] - margin, min[1] - margin, min[2] - margin},
                {max[0] + margin, max[1] + margin, max[2] + margin}};
    }
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] bool intersects(const Aabb& other) const noexcept;
    // 仅当三个轴上的交叠长度都严格大于 min_depth 时返回交集。
    [[nodiscard]] std::optional<Aabb> volume_intersection(const Aabb& other, double min_depth = 0) const noexcept;
    [[nodiscard]] double distance_squared(std::array<double, 3> point) const noexcept;

private:
    // 索引构建及查询入口已校验坐标，遍历时只比较分离轴。
    friend class AabbIndex;
    bool intersects_valid(const Aabb& other) const noexcept {
        for (int d = 0; d < 3; ++d)
            if (max[d] < other.min[d] || other.max[d] < min[d]) return false;
        return true;
    }
};

struct AabbDifference {
    std::array<Aabb, 6> pieces{};
    std::size_t count = 0;
    bool cut = false;
};

// 三轴交叠均超过 min_depth 时沿 X、Y、Z 依次切分。只保留各边不短于 min_side 的正体积盒。
// 未切中也按同一条件保留原盒。盒无效或阈值非有限、负数时返回空值。
[[nodiscard]] std::optional<AabbDifference> subtract_aabb(Aabb source, const Aabb& cutter,
                                                          double min_depth = 0, double min_side = 0) noexcept;

// 以下两项原位重排正体积盒，返回有效前缀。无效输入返回空视图且不改动数组。
// 按 X、Y、Z 各扫描一轮，仅合并整面重合的相邻盒。
[[nodiscard]] std::span<Aabb> merge_full_faces(std::span<Aabb> boxes) noexcept;
// 找出首盒所在的连通片。两轴的交叠长度必须大于零，第三轴允许不超过 max_gap 的间隙。
[[nodiscard]] std::span<Aabb> partition_face_component(std::span<Aabb> boxes, double max_gap = 0) noexcept;

// 球心相对线段起点的位移和单位方向。返回 [0, length] 内首次接触距离，起点在球内返回零。
[[nodiscard]] std::optional<double> segment_sphere_entry(std::array<double, 3> center_from_start,
                                                         std::array<double, 3> unit_direction,
                                                         double length, double radius) noexcept;

} // namespace gametools::math
