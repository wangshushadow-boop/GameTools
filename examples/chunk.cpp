#include <gametools/voxel/chunk.hpp>

int main() {
    using namespace gametools::voxel;
    const Coord cells[]{{-1, 5, 5}};
    const auto address = split_cell(cells[0], 16);
    if (!address || address->chunk != Coord{-1, 0, 0} || address->local != Coord{15, 5, 5}) return 1;
    if (join_cell(*address, 16) != cells[0]) return 2;

    const ChunkUpdates expected{{{-1, 0, 0}}, {{-1, 0, 0}, {0, 0, 0}}};
    return affected_chunks(cells, 16) == expected ? 0 : 3;
}
