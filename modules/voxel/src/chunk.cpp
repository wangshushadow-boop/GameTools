#include <gametools/voxel/chunk.hpp>
#include <cstddef>
#include <limits>
#include <map>

namespace gametools::voxel {
namespace {

constexpr auto lowest = std::numeric_limits<std::int64_t>::min();
constexpr auto highest = std::numeric_limits<std::int64_t>::max();

// 计算 block * size + offset。负块从下一块起点回退，避免最小坐标所在块的起点溢出。
std::optional<std::int64_t> compose(std::int64_t block, std::int64_t offset, std::int64_t size) noexcept {
    if (offset < 0 || offset >= size) return std::nullopt;
    if (block >= 0) {
        if (block > (highest - offset) / size) return std::nullopt;
        return block * size + offset;
    }
    const auto back = size - offset;
    if (block + 1 < (lowest + back) / size) return std::nullopt;
    return (block + 1) * size - back;
}

} // namespace

std::optional<ChunkAddress> split_cell(Coord cell, std::int64_t size) noexcept {
    if (size <= 0) return std::nullopt;
    ChunkAddress address;
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        auto block = cell[axis] / size;
        auto offset = cell[axis] % size;
        // C++ 整除向零截断，负余数需要归到前一块。
        if (offset < 0) {
            --block;
            offset += size;
        }
        address.chunk[axis] = block;
        address.local[axis] = offset;
    }
    return address;
}

std::optional<Coord> join_cell(ChunkAddress address, std::int64_t size) noexcept {
    if (size <= 0) return std::nullopt;
    Coord cell;
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        const auto value = compose(address.chunk[axis], address.local[axis], size);
        if (!value) return std::nullopt;
        cell[axis] = *value;
    }
    return cell;
}

std::optional<std::int64_t> local_index(Coord local, std::int64_t size) noexcept {
    if (size <= 0 || local[2] < 0 || local[2] >= size) return std::nullopt;
    const auto row = compose(local[2], local[1], size);
    if (!row) return std::nullopt;
    return compose(*row, local[0], size);
}

std::optional<Coord> local_coord(std::int64_t index, std::int64_t size) noexcept {
    if (size <= 0 || index < 0) return std::nullopt;
    const auto row = index / size;
    const auto z = row / size;
    if (z >= size) return std::nullopt;
    return Coord{index % size, row % size, z};
}

std::optional<ChunkUpdates> affected_chunks(std::span<const Coord> cells, std::int64_t size) {
    if (size <= 0) return std::nullopt;
    // 同一块可能既是邻块又有内容变化。后续的邻接标记不能覆盖内容变化。
    std::map<Coord, bool> touched;
    for (const auto& cell : cells) {
        const auto [chunk, local] = *split_cell(cell, size);
        touched[chunk] = true;
        for (std::size_t axis = 0; axis < cell.size(); ++axis) {
            if (local[axis] == 0) {
                if (cell[axis] == lowest) return std::nullopt;
                auto neighbor = chunk;
                --neighbor[axis];
                touched.try_emplace(neighbor, false);
            }
            if (local[axis] == size - 1) {
                if (cell[axis] == highest) return std::nullopt;
                auto neighbor = chunk;
                ++neighbor[axis];
                touched.try_emplace(neighbor, false);
            }
        }
    }
    ChunkUpdates result;
    result.changed.reserve(touched.size());
    result.refresh.reserve(touched.size());
    for (const auto& [chunk, changed] : touched) {
        if (changed) result.changed.push_back(chunk);
        result.refresh.push_back(chunk);
    }
    return result;
}

} // namespace gametools::voxel
