#include <gametools/math/range.hpp>
#include <cstdio>
#include <limits>

using gametools::math::map_u32;
constexpr auto low = std::numeric_limits<std::int32_t>::min();
constexpr auto high = std::numeric_limits<std::int32_t>::max();
constexpr auto last = std::numeric_limits<std::uint32_t>::max();

static_assert(!map_u32(0, high, low));
static_assert(map_u32(0, low, high) == low && map_u32(last, low, high) == high);
static_assert(map_u32(0x7fffffffu, low, high) == -1 && map_u32(0x80000000u, low, high) == 0);
static_assert(map_u32(0, high, high) == high && map_u32(last, low, low) == low);

int main() {
    // 从桶号反求首尾样本，对照非整除宽度、跨零和单值区间。
    for (int width = 1; width <= 513; ++width) {
        const int start = -width / 2;
        const int end = start + width - 1;
        const auto first = [width](std::int64_t i) { return ((i << 32) + width - 1) / width; };
        for (int i = 0; i < width; ++i) {
            const auto a = static_cast<std::uint32_t>(first(i));
            const auto b = static_cast<std::uint32_t>(first(i + 1) - 1);
            if (map_u32(a, start, end) != start + i || map_u32(b, start, end) != start + i) {
                std::fprintf(stderr, "width=%d bucket=%d\n", width, i);
                return 1;
            }
        }
    }
    return 0;
}
