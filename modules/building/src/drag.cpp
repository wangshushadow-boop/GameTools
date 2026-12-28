#include <gametools/building/projection.hpp>
#include "rigid_math.hpp"

namespace gametools::building {
namespace {

using detail::dot;

constexpr double parallel = 1.e-6;
constexpr double tie = 1.e-8;

bool valid(DragRay ray) noexcept {
    return detail::finite(ray.eye) && detail::finite(ray.aim) && std::abs(dot(ray.aim,ray.aim)-1.) <= parallel;
}

// 只比较三根局部轴在屏幕上的方向，格距与构件长短不影响选轴。
int line_axis(LocalPoint view, LocalPoint drag) noexcept {
    int axis = 0;
    double best = -1.;
    for (int i = 0; i < 3; ++i) {
        const double visible = 1. - view[i]*view[i];
        if (visible < .2*.2) continue;
        const double score = drag[i]*drag[i]/visible;
        if (score > best+tie || (std::abs(score-best) <= tie && std::abs(view[i]) < std::abs(view[axis]))) {
            best = score;
            axis = i;
        }
    }
    return axis;
}

} // namespace

DragProjection project_drag(DragRay start, DragRay end, int contact_axis, bool line,
                            double max_distance, int locked_axis) noexcept {
    if (!valid(start) || !valid(end) || contact_axis < 0 || contact_axis > 2 ||
        locked_axis < -1 || locked_axis > 2 || !(max_distance > 0.) || !std::isfinite(max_distance))
        return {DragStatus::Invalid};

    // 把起始射线上与吸附点同深度的位置投回当前视野，消除相机自身的转动和位移。
    const double depth = -dot(start.eye,start.aim);
    if (!(depth > 0.)) return {DragStatus::Miss};
    if (depth > max_distance) return {DragStatus::TooFar};
    LocalPoint focus, view, drag;
    for (int i = 0; i < 3; ++i) focus[i] = start.eye[i]-end.eye[i] + depth*start.aim[i];
    const double distance = std::sqrt(dot(focus,focus));
    if (!std::isfinite(distance)) return {DragStatus::Invalid};
    if (distance == 0.) return {DragStatus::Miss};
    for (int i = 0; i < 3; ++i) view[i] = focus[i]/distance;
    const double cosine = dot(view,end.aim);
    for (int i = 0; i < 3; ++i) drag[i] = end.aim[i]-cosine*view[i];
    const double length = std::sqrt(dot(drag,drag));
    if (length <= parallel && cosine > 0. && locked_axis < 0) {
        if (distance > max_distance) return {DragStatus::TooFar};
        return {DragStatus::Ready,{},contact_axis,-1};
    }
    if (length > 0.) for (auto& v : drag) v /= length;

    if (line) {
        const int axis = locked_axis < 0 ? line_axis(view,drag) : locked_axis;
        // 直线固定，求交辅助面朝向当前视点。绕到背面时法向随之翻转，延伸方向保持不变。
        auto normal = view;
        normal[axis] = 0.;
        const double denominator = dot(end.aim,normal);
        if (denominator <= parallel) return {DragStatus::Miss};
        const double to = dot(focus,normal)/denominator;
        if (to <= 0.) return {DragStatus::Miss};
        if (to > max_distance) return {DragStatus::TooFar};
        int w = (axis+1)%3;
        const int other = (axis+2)%3;
        if (std::abs(start.aim[other]) > std::abs(start.aim[w])) w = other;
        LocalPoint delta{};
        delta[axis] = to*end.aim[axis]-focus[axis];
        return {DragStatus::Ready,delta,w,axis};
    }

    // 先试接面；优先包含拖动方向且在当前视角下清晰的平面。锁定后只求交一次。
    DragProjection result{DragStatus::Miss};
    double best = -1.;
    for (int i = 0; i < (locked_axis < 0 ? 3 : 1); ++i) {
        const int w = locked_axis < 0 ? (contact_axis+i)%3 : locked_axis;
        if (std::abs(end.aim[w]) < parallel) continue;
        // 初始射线恰好在面内时，换视点后仍可从该射线的同深度点起铺。
        const bool along = std::abs(start.aim[w]) < parallel;
        if (along && std::abs(start.eye[w]) > depth*parallel) continue;
        const double from = along ? depth : -start.eye[w]/start.aim[w];
        const double to = -end.eye[w]/end.aim[w];
        if (from <= 0. || to <= 0.) continue;
        if (from > max_distance || to > max_distance) {
            if (best < 0.) result.status = DragStatus::TooFar;
            continue;
        }
        const double score = (1.-drag[w]*drag[w])*view[w]*view[w];
        if (score <= best+tie) continue;
        best = score;
        // 两个交点相减，吸附造成的起始偏差不计入格数。
        result = {DragStatus::Ready,{},w,w};
        for (int k = 0; k < 3; ++k)
            if (k != w) result.delta[k] = (end.eye[k]-start.eye[k]) + (to*end.aim[k]-from*start.aim[k]);
        if (!detail::finite(result.delta)) return {DragStatus::Invalid};
    }
    return result;
}

} // namespace gametools::building
