#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gametools::voxel {

// 按 X、Y、Z 排列，块长以单元数计，必须为正。
using Coord = std::array<std::int64_t, 3>;

struct ChunkAddress {
    Coord chunk;
    Coord local;

    bool operator==(const ChunkAddress&) const = default;
};

// 各轴向下取整，块内坐标范围为 [0, size)。非法输入或结果越界返回空值。
[[nodiscard]] std::optional<ChunkAddress> split_cell(Coord cell, std::int64_t size) noexcept;
[[nodiscard]] std::optional<Coord> join_cell(ChunkAddress address, std::int64_t size) noexcept;

// 可选的块内线性布局，X 最快，Z 最慢。
[[nodiscard]] std::optional<std::int64_t> local_index(Coord local, std::int64_t size) noexcept;
[[nodiscard]] std::optional<Coord> local_coord(std::int64_t index, std::int64_t size) noexcept;

struct ChunkUpdates {
    std::vector<Coord> changed; // 内容变化的块
    std::vector<Coord> refresh; // 包括 changed 及触及的面邻块

    bool operator==(const ChunkUpdates&) const = default;
};

// 输入实际变化的单元坐标。两个集合各自按字典序去重，所需邻格越界时整批拒绝。
[[nodiscard]] std::optional<ChunkUpdates> affected_chunks(
    std::span<const Coord> cells, std::int64_t size);

} // namespace gametools::voxel
