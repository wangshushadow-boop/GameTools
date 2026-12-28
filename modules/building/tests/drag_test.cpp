#include <gametools/building/projection.hpp>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "drag_test.cpp:%d\n", line); ++failures; }
    };
    // 吸附点与起始射线相差 (4,-3,0)。绕到背面或平移相机看向同一终点，格数不变。
    constexpr DragRay start{{4,-3,100},{0,0,-1}};
    constexpr DragRay front{start.eye,{.6,0,-.8}};
    constexpr DragRay back{{4,-3,-100},{.6,0,.8}};
    constexpr DragRay moved{{79,-3,140},{0,0,-1}};
    for (bool line : {false,true}) {
        const int axis = line ? 0 : 2;
        const auto origin = project_drag(start,start,1,line,100);
        check(origin.status == DragStatus::Ready && origin.locked_axis == -1 && origin.normal_axis == 1 &&
              origin.delta == LocalPoint{}, __LINE__);
        for (auto ray : {front,back,moved}) {
            const auto drag = project_drag(start,ray,1,line,150);
            check(drag.status == DragStatus::Ready && drag.normal_axis == 2 && drag.locked_axis == axis &&
                  std::abs(drag.delta[0]-75) < 1.e-8 && !drag.delta[1] && !drag.delta[2], __LINE__);
            const auto locked = project_drag(start,ray,1,line,150,axis);
            check(locked.status == DragStatus::Ready && locked.delta == drag.delta, __LINE__);
        }
        // 回到起点保留原轴。平行、背向或超出射线长度均拒绝，不能自动改轴。
        const auto returned = project_drag(start,start,1,line,100,axis);
        check(returned.status == DragStatus::Ready && returned.locked_axis == axis &&
              returned.delta == LocalPoint{}, __LINE__);
        check(project_drag(start,front,1,line,125,axis).status == DragStatus::Ready &&
              project_drag(start,front,1,line,124,axis).status == DragStatus::TooFar, __LINE__);
        for (auto aim : {LocalPoint{1,0,0},LocalPoint{0,0,1}}) {
            const auto miss = project_drag(start,{start.eye,aim},1,line,200,axis);
            check(miss.status == DragStatus::Miss && miss.delta == LocalPoint{} && miss.locked_axis == -1, __LINE__);
        }
    }

    // 正上方起按、移到侧面后首次决定展开面。起始射线就在该平面内。
    constexpr DragRay top{{0,0,100},{0,0,-1}}, side{{100,0,0},{-.8,0,.6}};
    const auto panel = project_drag(top,side,2,false,200);
    check(panel.status == DragStatus::Ready && panel.normal_axis == 0 && panel.delta == LocalPoint{0,0,75}, __LINE__);
    const auto line = project_drag(top,side,2,true,200);
    check(line.status == DragStatus::Ready && line.locked_axis == 2 && line.delta == panel.delta, __LINE__);

    // 纵向移动光标不改变已锁定的横向长度，面内铺设仍同时响应两轴。
    constexpr DragRay diagonal{{79,-3,100},{0,.6,-.8}};
    check(project_drag(start,diagonal,2,true,200,0).delta == LocalPoint{75,0,0} &&
          project_drag(start,diagonal,2,false,200,2).delta == LocalPoint{75,75,0}, __LINE__);
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    check(project_drag(start,front,3,false,200).status == DragStatus::Invalid &&
          project_drag(start,front,0,true,200,-2).status == DragStatus::Invalid &&
          project_drag(start,front,0,true,200,3).status == DragStatus::Invalid &&
          project_drag(start,front,0,true,0).status == DragStatus::Invalid &&
          project_drag(start,{front.eye,{}},0,true,200).status == DragStatus::Invalid &&
          project_drag(start,{{nan,0,0},front.aim},0,false,200).status == DragStatus::Invalid, __LINE__);
    return failures != 0;
}
