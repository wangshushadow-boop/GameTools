#include <gametools/building/projection.hpp>
#include "rigid_math.hpp"

namespace gametools::building {
namespace {

using detail::dot;

constexpr double parallel = 1.e-6;
constexpr double tie = 1.e-8;
constexpr double min_visible = .2;

bool valid(DragRay ray) noexcept {
    return detail::finite(ray.eye) && detail::finite(ray.aim) && std::abs(dot(ray.aim,ray.aim)-1.) <= parallel;
}

// 只比较三根局部轴在屏幕上的方向，格距与构件长短不影响选轴。
int line_axis(LocalPoint view, LocalPoint drag) noexcept {
    int axis = 0;
    double best = -1.;
    for (int i = 0; i < 3; ++i) {
        const double visible = 1. - view[i]*view[i];
        if (visible < min_visible*min_visible) continue;
        const double score = drag[i]*drag[i]/visible;
        if (score > best+tie || (std::abs(score-best) <= tie && std::abs(view[i]) < std::abs(view[axis]))) {
            best = score;
            axis = i;
        }
    }
    return axis;
}

} // namespace

LocalPoint DragRay::focus() const noexcept {
    const double depth = -dot(eye,aim);
    LocalPoint point{};
    for (int i = 0; i < 3; ++i) point[i] = eye[i] + depth*aim[i];
    return point;
}

std::optional<LocalPoint> drag_aim(LocalPoint to_end, LocalPoint shift,
                                   LocalPoint axis, bool line) noexcept {
    LocalPoint aim{};
    for (int i = 0; i < 3; ++i) aim[i] = to_end[i] + shift[i];
    const double distance = std::sqrt(dot(to_end,to_end));
    const double length = std::sqrt(dot(aim,aim));
    if (!(distance > 0.) || !(length > 0.) || !std::isfinite(distance) || !std::isfinite(length))
        return std::nullopt;
    for (double& v : aim) v /= length;
    if (axis == LocalPoint{}) return aim;
    if (!(std::abs(dot(axis,axis)-1.) <= parallel)) return std::nullopt;

    // 线的辅助面包含这条线并朝向视点。新旧射线都应清晰可见且不跨过平行位置。
    LocalPoint normal = axis;
    if (line) {
        const double along = dot(to_end,axis);
        for (int i = 0; i < 3; ++i) normal[i] = (to_end[i]-along*axis[i])/distance;
    }
    const double limit = min_visible*std::sqrt(dot(normal,normal));
    const double from = dot(to_end,normal), to = dot(aim,normal);
    if (from*to <= 0. || std::abs(from) < limit*distance || std::abs(to) < limit) return std::nullopt;
    return aim;
}

DragProjection project_drag(DragRay start, DragRay end, int contact_axis, bool line,
                            double max_distance, int locked_axis) noexcept {
    if (!valid(start) || !valid(end) || contact_axis < 0 || contact_axis > 2 ||
        locked_axis < -1 || locked_axis > 2 || !(max_distance > 0.) || !std::isfinite(max_distance))
        return {DragStatus::Invalid};

    // 直线与平面共用同一个固定起点，换视角只改变求交射线。
    const double depth = -dot(start.eye,start.aim);
    if (!(depth > 0.)) return {DragStatus::Miss};
    if (depth > max_distance) return {DragStatus::TooFar};
    LocalPoint focus = start.focus(), view, drag;
    for (int i = 0; i < 3; ++i) focus[i] -= end.eye[i];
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
        if (denominator <= parallel || (locked_axis < 0 && denominator < min_visible*std::sqrt(dot(normal,normal))))
            return {DragStatus::Miss};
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
        if (std::abs(end.aim[w]) < (locked_axis < 0 ? min_visible : parallel)) continue;
        const double to = focus[w]/end.aim[w];
        if (to <= 0.) continue;
        if (to > max_distance) {
            if (best < 0.) result.status = DragStatus::TooFar;
            continue;
        }
        const double score = (1.-drag[w]*drag[w])*view[w]*view[w];
        if (score <= best+tie) continue;
        best = score;
        result = {DragStatus::Ready,{},w,w};
        for (int k = 0; k < 3; ++k)
            if (k != w) result.delta[k] = to*end.aim[k]-focus[k];
        if (!detail::finite(result.delta)) return {DragStatus::Invalid};
    }
    return result;
}

} // namespace gametools::building
