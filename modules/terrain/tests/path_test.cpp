#include <gametools/terrain/path.hpp>
#include <limits>

using namespace gametools::terrain;

int main() {
    const Point p{-24, 3, 0};
    const Point tunnel[] = {{-28, 0, 0}, {-28, 0, 0}, {-20, 0, 0}, {-20, 0, 4}};
    const auto single = closest_on_path(p, std::span{tunnel}.first(1));
    if (!single || single->segment != 0 || single->t != 0 || single->distance != 5) return 1;
    const auto middle = closest_on_path(p, tunnel);
    if (!middle || middle->distance != 3 || middle->segment != 1 ||
        middle->closest != Point{-24, 0, 0} || middle->t != .5) return 1;
    const auto bend = closest_on_path(tunnel[2], tunnel);
    if (!bend || bend->segment != 1 || bend->t != 1 || bend->distance != 0) return 1;
    const auto end = closest_on_path({-20, 0, 5}, tunnel);
    if (!end || end->distance != 1 || end->segment != 2 || end->t != 1) return 1;
    const Point backtrack[] = {{1, 0, 0}, {0, 0, 0}, {1, 0, 0}};
    const auto first = closest_on_path({.1, 0, 0}, backtrack);
    if (!first || first->segment != 0 || first->t != .9) return 1;
    const Point invalid[] = {p, {std::numeric_limits<double>::quiet_NaN(), 0, 1}};
    if (closest_on_path(p, {}) || closest_on_path(p, invalid)) return 1;
    const auto repeat = closest_on_path(p, tunnel);
    return repeat && repeat->closest == middle->closest && repeat->distance == middle->distance ? 0 : 1;
}
