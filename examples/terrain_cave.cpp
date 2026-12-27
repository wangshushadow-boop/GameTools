#include <gametools/terrain/field.hpp>

int main() {
    using namespace gametools::terrain;
    const Point tunnel[] = {{-3, 98, 0}, {3, 98, 0}};
    const BrushRange range{1.5, 1.75};
    const auto box = brush_bounds(tunnel, range);
    if (!box) return 1;

    const Point position{0, 98, 0};
    for (int i = 0; i < 3; ++i)
        if (position[i] < box->min[i] || position[i] > box->max[i]) return 1;
    const auto rock = shell_density(position, 100, 0);
    const auto hit = closest_on_path(position, tunnel);
    if (!rock || !hit) return 1;

    // 距地表两米的岩石被半径 1.5 米的隧道贯穿。
    const auto cave = apply_brush(*rock, hit->distance, range, Brush::Dig);
    return *rock < 0 && cave && *cave > 0 ? 0 : 1;
}
