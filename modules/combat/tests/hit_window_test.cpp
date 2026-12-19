#include <gametools/combat/hit_window.hpp>
#include <algorithm>
#include <array>
#include <initializer_list>

int main() {
    using namespace gametools::combat;
    constexpr HitWindow attack[]{{100, 160}, {240, 280}};
    constexpr std::array sentinels{HitSlice{7, 1, 2}, HitSlice{8, 3, 4}, HitSlice{9, 5, 6}};
    const auto matches = [&](std::span<const HitWindow> windows, std::int64_t duration,
                             std::int64_t from, std::int64_t to, std::initializer_list<HitSlice> expected) {
        auto out = sentinels;
        const auto result = collect_hit_slices(windows, duration, from, to, out);
        auto want = sentinels;
        if (expected.size() > want.size()) return false;
        std::copy(expected.begin(), expected.end(), want.begin());
        return result.status == WindowStatus::Success && result.count == expected.size() && out == want;
    };

    if (!matches({}, 300, 0, 300, {}) || !matches(attack, 300, 90, 100, {}) ||
        !matches(attack, 300, 160, 240, {}) || !matches(attack, 300, 125, 125, {})) return 1;
    if (!matches(attack, 300, 100, 101, {{0, 100, 101}}) ||
        !matches(attack, 300, 250, 300, {{1, 250, 280}})) return 2;
    if (!matches(attack, 300, 90, 300, {{0, 100, 160}, {1, 240, 280}}) ||
        !matches(attack, 300, 140, 250, {{0, 140, 160}, {1, 240, 250}})) return 3;

    constexpr HitWindow adjacent[]{{0, 20}, {20, 40}, {40, 60}};
    if (!matches(adjacent, 60, 20, 40, {{1, 20, 40}}) ||
        !matches(adjacent, 60, 39, 60, {{1, 39, 40}, {2, 40, 60}})) return 4;
    constexpr HitWindow last[]{{INT64_MAX - 2, INT64_MAX}};
    if (!matches(last, INT64_MAX, INT64_MAX - 1, INT64_MAX, {{0, INT64_MAX - 1, INT64_MAX}})) return 5;

    auto out = sentinels;
    const auto small = std::span{out}.first(1);
    const auto short_result = collect_hit_slices(attack, 300, 90, 300, small);
    if (short_result.status != WindowStatus::BufferTooSmall || short_result.count != 2 || out != sentinels)
        return 6;
    const auto empty = collect_hit_slices(attack, 300, 100, 100, {});
    if (empty.status != WindowStatus::Success || empty.count) return 7;

    const auto rejects = [&](std::span<const HitWindow> windows, std::int64_t duration,
                             std::int64_t from, std::int64_t to) {
        const auto result = collect_hit_slices(windows, duration, from, to, small);
        return result.status == WindowStatus::InvalidInput && !result.count && out == sentinels;
    };
    if (!rejects({}, 0, 0, 0) || !rejects(attack, 300, -1, 10) || !rejects(attack, 300, 100, 99) ||
        !rejects(attack, 300, 0, 301)) return 8;
    constexpr HitWindow bad_tail[]{{100, 160}, {240, 280}, {285, 301}};
    if (!rejects(bad_tail, 300, 0, 300) || !rejects(bad_tail, 300, 0, 0)) return 9;
    for (const auto bad : {HitWindow{-1, 10}, HitWindow{1, 1}, HitWindow{5, 4}}) {
        if (!rejects(std::span{&bad, 1}, 300, 0, 300)) return 10;
    }
    constexpr HitWindow overlap[]{{100, 160}, {159, 170}};
    constexpr HitWindow unsorted[]{{100, 160}, {10, 20}};
    if (!rejects(overlap, 300, 0, 300) || !rejects(unsorted, 300, 0, 300)) return 11;
    return 0;
}
