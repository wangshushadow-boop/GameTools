#include <gametools/math/obb.hpp>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::math;
using Point = std::array<double,3>;
using Ring = std::vector<Point>;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) {
            std::fprintf(stderr,"obb_test.cpp:%d\n",line);
            ++failures;
        }
    };
    const Point low{}, high{2,2,2};
    const Obb<> box(low,high);
    constexpr double tol = .125, tiny = 1.e-16;
    for (const auto& face : box.faces()) check(signed_area(face.loop,face.normal) == 4, __LINE__);
    const auto shifted = [](double x) { return Obb<>({x,0,0},{x+2,2,2}); };
    check(!box.penetrates(shifted(2),0,tiny), __LINE__);
    check(!box.penetrates(shifted(2-tol),tol,tiny), __LINE__);
    check(box.penetrates(shifted(2-2*tol),tol,tiny), __LINE__);
    check(!box.penetrates(box,-1,tiny) && !box.penetrates(box,0,1), __LINE__);
    const Obb<> inner({.5,.5,.5},{1,1,1});
    const auto inside = box.intersection_bounds(inner,0);
    check(inside && inside->min == Point{.5,.5,.5} && inside->max == Point{1,1,1}, __LINE__);

    // 绕 Z 转 45 度。先让两个外包盒在角部相交，再让实际交集成为三棱柱。
    const double root = std::sqrt(2.);
    const auto rotate = [&](Point p) -> Point { return {(p[0]-p[1])/root,(p[0]+p[1])/root,p[2]}; };
    const auto diamond = [&](double y) {
        Obb<> result({-1,-1,-1},{1,1,1});
        result.transform([&](Point p) -> Point {
            const auto v = rotate(p);
            return {3+v[0],y+v[1],1+v[2]};
        },rotate);
        return result;
    };
    check(!box.penetrates(diamond(3),0,tiny) && !box.intersection_bounds(diamond(3),0), __LINE__);
    const auto cut = diamond(1);
    const auto bounds = box.intersection_bounds(cut,1.e-8);
    check(box.penetrates(cut,0,tiny) && bounds && std::abs(bounds->min[0]-(3-root)) < 1.e-12 &&
          std::abs(bounds->min[1]-(2-root)) < 1.e-12 && std::abs(bounds->max[1]-root) < 1.e-12, __LINE__);

    // 截面可以零厚，实体必须有体积。无效裁剪不能改动输入。
    const Point flat{2,2,0};
    const Obb<> empty(low,flat);
    auto section = axis_rectangle<Ring>(low,flat,2,0,false);
    check(empty.empty() && !box.penetrates(empty,0,tiny) && section == box.faces()[4].loop, __LINE__);
    box.clip(section,-1);
    check(section == box.faces()[4].loop && !box.intersection_bounds(empty,0), __LINE__);
    check(axis_rectangle<Ring>(high,low,2,1,true).empty(), __LINE__);
    check(axis_rectangle<Ring>(low,Point{2,std::numeric_limits<double>::infinity(),2},2,1,true).empty(), __LINE__);

    // 面距与点到边的距离均含边界。点只检查投影，单独控制面距。
    const auto& top = box.faces()[5];
    const auto contact = [&](double gap) {
        const Obb<> other({1,0,2+gap},{3,2,4});
        return intersect_opposed_faces(top,other.faces()[4],0,tol,0,0);
    };
    check(signed_area(contact(tol),top.normal) == 2 && contact(2*tol).empty(), __LINE__);
    check(intersect_opposed_faces(top,top,0,tol,0,0).empty(), __LINE__);
    check(top.contains_projection({2+tol,1,12},tol) && !top.contains_projection({2+2*tol,1,2},tol), __LINE__);
    const auto adjacent = [&](double y) {
        return share_edge(top.loop,Obb<>({2,y,0},{4,4,2}).faces()[5].loop,tol,0);
    };
    check(adjacent(1) && !adjacent(2-tol) && !adjacent(2), __LINE__);
    return failures != 0;
}
