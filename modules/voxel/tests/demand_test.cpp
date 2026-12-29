#include <gametools/voxel/demand.hpp>
#include <array>
#include <cstdio>
#include <limits>
#include <tuple>

int main() {
    using namespace gametools::voxel;
    using T = ChunkTier;
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr, "demand_test.cpp:%d\n", line);
            ++failures;
        }
    };

    constexpr double inf = std::numeric_limits<double>::infinity();
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    check(!ChunkBands::make(-1, 2, 3, 4) && !ChunkBands::make(1, 0, 3, 4) &&
          !ChunkBands::make(1, 2, 1, 4) && !ChunkBands::make(1, 2, 3, 2), __LINE__);
    check(!ChunkBands::make(1, 2, nan, 4) && !ChunkBands::make(1, 2, 3, inf) &&
          !ChunkBands::make(1, 2, 3, 1e200) && !ChunkBands::make(1e-200, 1, 2, 3), __LINE__);
    const auto point = ChunkBands::make(0, 0, 0, 0);
    check(point && point->observe(0) == ChunkPriority{T::Core, 0, false} && !point->observe(1), __LINE__);

    // 两种不同观察半径，逐点对照原来的闭球分层与缓存续订规则。
    for (const double step : {24., 48.}) {
        const auto bands = ChunkBands::make(step, 2*step, 3*step, 4*step);
        if (!bands) return 1;
        for (const double invalid : {-1., nan, inf, std::nextafter(16*step*step, inf)})
            check(!bands->observe(invalid), __LINE__);
        for (int d = 0; d <= 16*step*step; ++d) {
            const auto tier = d <= step*step ? T::Core : d <= 4*step*step ? T::Active :
                              d <= 9*step*step ? T::Preload : T::Cache;
            const auto p = bands->observe(d);
            check(p && *p == ChunkPriority{tier, double(d), false} &&
                  p->subscribe(true) && p->subscribe(false) == (tier <= T::Preload), __LINE__);
        }
    }

    const std::array<ChunkPriority, 7> demands{{
        {T::Required, 81., false}, {T::Core, 4., true}, {T::Core, 0., false},
        {T::Active, 16., false}, {T::Preload, 36., true}, {T::Preload, 1., false}, {T::Cache, 25., false}}};
    for (const auto& a : demands) {
        ChunkPriority initial;
        initial.merge(a);
        initial.merge(a);
        check(initial == a, __LINE__);
        for (const auto& b : demands) {
            auto ab = a, ba = b;
            ab.merge(b);
            ba.merge(a);
            check(ab == ba && ab.tier == std::min(a.tier, b.tier) &&
                  ab.distance_squared == std::min(a.distance_squared, b.distance_squared) &&
                  ab.ahead == (a.ahead || b.ahead), __LINE__);
            check((a < b) == (std::tuple(a.tier, !a.ahead, a.distance_squared) <
                              std::tuple(b.tier, !b.ahead, b.distance_squared)), __LINE__);
            for (const auto& c : demands) {
                auto left = ab, right = a, bc = b;
                left.merge(c);
                bc.merge(c);
                right.merge(bc);
                check(left == right, __LINE__);
            }
        }
    }
    auto retained = demands.back();
    for (const double invalid : {-1., nan, inf}) retained.merge({T::Required, invalid, true});
    retained.merge({static_cast<T>(255), 0., true});
    check(retained == demands.back(), __LINE__);
    return failures ? 1 : 0;
}
