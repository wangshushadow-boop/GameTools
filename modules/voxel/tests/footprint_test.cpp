#include <gametools/voxel/footprint.hpp>
#include <cstdio>
#include <limits>

int main() {
    using namespace gametools::voxel;
    using S = FootprintStatus;
    int failures = 0;
    const auto expect = [&](Region region, Footprint shape, std::size_t limit,
                            const FootprintResult& expected, int line) {
        if (collect_cells(region, shape, limit) != expected) {
            std::fprintf(stderr, "footprint_test.cpp:%d\n", line);
            ++failures;
        }
    };
    const Region box{{-16, -16, -16}, {32, 32, 32}};
    expect(box, {{}, 0}, 1, {S::Success, {{}}, 1}, __LINE__);
    expect(box, {{}, 1}, 7, {S::Success, {{-1,0,0}, {0,-1,0}, {0,0,-1}, {}, {0,0,1}, {0,1,0}, {1,0,0}}, 27}, __LINE__);
    expect(box, {{}, 1}, 1, {S::LimitExceeded, {}, 11}, __LINE__);
    expect(box, {{}, 0}, 0, {S::LimitExceeded, {}, 1}, __LINE__);
    expect(box, {{0,1,0}, 0, 1}, 3, {S::Success, {{}, {0,1,0}, {0,2,0}}, 3}, __LINE__);
    expect(box, {{}, 1, 0}, 5, {S::Success, {{-1,0,0}, {0,0,-1}, {}, {0,0,1}, {1,0,0}}, 9}, __LINE__);
    expect(box, {{17,0,0}, 1}, 0, {S::Success}, __LINE__);
    expect(box, {{16,0,0}, 1}, 1, {S::Success, {{15,0,0}}, 9}, __LINE__);
    expect(box, {{16,16,16}, 1}, 0, {S::Success, {}, 1}, __LINE__);
    constexpr auto lo = std::numeric_limits<std::int64_t>::min();
    constexpr auto hi = std::numeric_limits<std::int64_t>::max();
    constexpr auto r = std::numeric_limits<std::uint32_t>::max();
    const Region corner{{lo, hi, hi - 1}, {1, 1, 2}};
    expect(corner, {{lo, hi, hi}, 1}, 2, {S::Success, {{lo,hi,hi-1}, {lo,hi,hi}}, 2}, __LINE__);
    expect(corner, {{hi, hi, hi}, r}, 0, {S::Success}, __LINE__);
    expect(corner, {{lo+r, hi, hi}, r}, 1, {S::Success, {{lo,hi,hi}}, 2}, __LINE__);
    expect(corner, {{lo+r, hi-r, hi}, r}, 0, {S::Success, {}, 2}, __LINE__);
    expect(corner, {{lo+r, hi-r, hi}, r, r}, 1, {S::Success, {{lo,hi,hi}}, 2}, __LINE__);
    expect({{}, {1,0,1}}, {{}, 1}, 1, {S::InvalidInput}, __LINE__);
    expect({{}, {hi,hi,1}}, {{}, 1}, 1, {S::InvalidInput}, __LINE__);
    expect({{hi,0,0}, {2,1,1}}, {{}, 1}, 1, {S::CoordinateOverflow}, __LINE__);
    return failures ? 1 : 0;
}
