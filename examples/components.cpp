#include <gametools/voxel/components.hpp>
#include <array>

int main() {
    using namespace gametools::voxel;
    const Region wall{{-1, 0, 0}, {3, 2, 1}};
    std::array<MaterialId, 6> materials{1, 0, 2, 1, 3, 2};
    const auto connected = label_components(wall, materials, RegionCoverage::Complete);
    if (connected != ComponentResult{ComponentStatus::Success, {1, 0, 1, 1, 1, 1}, {5}}) return 1;

    const CellEdit cut[]{{{0, 1, 0}, 0}};
    if (apply_edits(wall, materials, cut, 16).status != EditStatus::Success) return 2;
    const auto split = label_components(wall, materials, RegionCoverage::Complete);
    return split == ComponentResult{ComponentStatus::Success, {1, 0, 2, 1, 0, 2}, {2, 2}} ? 0 : 3;
}
