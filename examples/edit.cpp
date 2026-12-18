#include <gametools/voxel/edit.hpp>
#include <array>

int main() {
    using namespace gametools::voxel;
    const Region strip{{-1, 5, 5}, {2, 1, 1}};
    std::array<MaterialId, 2> materials{7, 0};
    const CellEdit edits[]{{{0, 5, 5}, 7}, {{-1, 5, 5}, 0}, {{0, 5, 5}, 7}};

    const auto preview = plan_edits(strip, materials, edits, 16);
    if (preview.status != EditStatus::Success || materials != std::array<MaterialId, 2>{7, 0}) return 1;
    const auto result = apply_edits(strip, materials, edits, 16);
    if (result != preview || materials != std::array<MaterialId, 2>{0, 7}) return 2;
    if (result.changes != std::vector<CellChange>{{{-1, 5, 5}, 7, 0}, {{0, 5, 5}, 0, 7}}) return 3;
    const ChunkUpdates expected{{{-1, 0, 0}, {0, 0, 0}}, {{-1, 0, 0}, {0, 0, 0}}};
    if (result.chunks != expected) return 4;

    const auto replay = apply_edits(strip, materials, edits, 16);
    return replay == EditResult{EditStatus::Success} ? 0 : 5;
}
