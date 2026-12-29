#include <gametools/math/aabb_index.hpp>
#include <gametools/planet/path.hpp>
#include <gametools/terrain/field.hpp>
#include <cmath>
#include <cstdint>
#include <vector>

int main() {
    using namespace gametools;
    constexpr planet::Point ridge[] = {{-60, 80, 0}, {60, 80, 0}};
    constexpr double heights[] = {4, 12};
    constexpr double radius = 100, half_width = 6;

    // 端点均在 Y = 80，山脊中段却经过 Y = 100。按短弧覆盖的完整高度范围建索引。
    constexpr planet::RadialRange layers{radius - 16, radius + 16};
    const auto box = planet::path_bounds(ridge, radius, half_width, layers);
    if (!box) return 1;
    const math::AabbIndex index({math::Aabb{box->min, box->max}});
    const math::Aabb chunk{{0, 96, 0}, {24, 120, 24}};
    const auto samples = chunk.expanded(1); // 多取一层法线采样点。
    if (layers.intersects_box(samples.min, samples.max) != true) return 1;
    std::vector<std::int32_t> candidates;
    index.find(samples, candidates);
    if (candidates.empty()) return 1;

    // 对候选山脊按弧长插值高度，再沿两侧衰减。
    const auto hit = planet::closest_on_path({0, 100, 0}, ridge, radius);
    if (!hit) return 1;
    const double peak = std::lerp(heights[hit->segment], heights[hit->segment + 1], hit->t);
    const auto height = terrain::falloff(hit->distance, half_width, peak);
    return height && std::abs(*height - 8) < 1e-10 ? 0 : 1;
}
