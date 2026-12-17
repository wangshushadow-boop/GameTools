#include <gametools/math/space.hpp>

int main() {
    using namespace gametools::math;
    const auto v = rotate(Quat{0, 1, 0, 0}, Vec3{1, 0, 0});
    return v && v->x == -1 && v->y == 0 && v->z == 0 ? 0 : 1;
}
