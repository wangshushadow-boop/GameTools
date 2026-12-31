#pragma once
#include <gametools/planet/sphere.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gametools::planet {

using Triangle = std::array<std::uint32_t, 3>;

struct GridSample {
    std::uint32_t triangle; // triangles() 中的面号。
    std::array<double, 3> weights; // 沿径向投影到平面三角形，顺序与三个顶点相同。
};

// 共享顶点的单位球三角网。由调用方按顶点编号保存高程等连续量。
class SphereGrid {
public:
    static constexpr unsigned max_subdivisions = 7;

    // 0 级为正二十面体，每级将一面细分为四面。超过上限返回空值。
    [[nodiscard]] static std::optional<SphereGrid> build(unsigned subdivisions);
    [[nodiscard]] std::span<const Point> directions() const noexcept { return directions_; }
    [[nodiscard]] std::span<const Triangle> triangles() const noexcept;
    // 单位球上最长的共边弦长。乘以实际半径即可确定顶点插值的保守影响范围。
    [[nodiscard]] double max_chord() const noexcept { return max_chord_; }
    // 与指定顶点共边的顶点编号，升序排列。越界时返回空视图。
    [[nodiscard]] std::span<const std::uint32_t> neighbors(std::size_t vertex) const noexcept;
    // 共边或共点优先较小面号。零向量或非有限方向返回空值。
    [[nodiscard]] std::optional<GridSample> locate(Point direction) const noexcept;

private:
    SphereGrid() = default;
    struct Ring {
        std::array<std::uint32_t, 6> vertices{};
        std::uint8_t count = 0;
    };
    std::vector<Point> directions_;
    std::vector<std::vector<Triangle>> levels_;
    std::vector<Ring> rings_;
    double max_chord_ = 0;
};

} // namespace gametools::planet
