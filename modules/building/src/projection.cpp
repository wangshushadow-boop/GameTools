#include <gametools/building/projection.hpp>
#include "rigid_math.hpp"
#include <limits>

namespace gametools::building {

double SnapWindow::radius(double depth, bool retained) const noexcept {
    if (!(depth > 0 && enter > 0 && exit >= enter && reference_depth > 0 && max_scale >= 1) ||
        !std::isfinite(depth + enter + exit + reference_depth + max_scale)) return 0;
    return (retained ? exit : enter) * std::clamp(depth / reference_depth, 1., max_scale);
}

bool SnapWindow::at_edge(double gap, double last, bool retained) const noexcept {
    const double threshold = radius(reference_depth, retained);
    if (!(threshold > 0 && last > 0) || !std::isfinite(last+gap)) return false;
    const double margin = retained ? std::min(last*.25, (exit-enter)*.5) : 0.;
    return gap < std::min(threshold,last*.5+margin);
}

std::optional<EndProjection> project_end(LocalPoint eye, LocalPoint aim, LocalPoint half, int sign,
                                         SnapWindow window, bool retained) noexcept {
    using detail::dot;
    if (!detail::valid_half(half) || !detail::finite(eye) || !detail::finite(aim) ||
        (sign != 1 && sign != -1) || std::abs(dot(aim,aim)-1) > 1.e-6) return std::nullopt;
    const double z = sign * half[2];
    const LocalPoint center{-eye[0], -eye[1], z-eye[2]};
    const double depth = dot(center, aim);
    const double radius = window.radius(depth, retained);
    if (!(radius > 0) || !std::isfinite(radius)) return std::nullopt;

    // 视线穿过矩形内部时投影距离为零。其余情况最近点必在四条边上。
    if (aim[2] != 0) {
        const double t = center[2] / aim[2];
        const double x = eye[0] + t*aim[0], y = eye[1] + t*aim[1];
        if (t > 0 && std::abs(x) <= half[0] && std::abs(y) <= half[1])
            return EndProjection{0,depth,{x,y,z}};
    }
    EndProjection best{std::numeric_limits<double>::infinity(),depth,{}};
    for (int axis = 0; axis < 2; ++axis) {
        for (int side : {-1,1}) {
            // 边上任一点相对相机为 p + t*e。最大化与视线的夹角余弦，解析求 t。
            auto p = center;
            p[1-axis] += side*half[1-axis];
            p[axis] = 0;
            const double along = dot(p,aim);
            const double bound = half[axis];
            const double x = along > 0 ?
                std::clamp(eye[axis] + aim[axis]*dot(p,p)/along, -bound, bound) :
                std::copysign(bound, aim[axis]);
            p[axis] = x-eye[axis];
            const double d = dot(p,aim);
            if (!(d > 0)) continue;
            LocalPoint delta;
            for (int i = 0; i < 3; ++i) delta[i] = p[i] - d*aim[i];
            const double tangent = std::sqrt(dot(delta,delta)) / d;
            if (tangent >= best.score) continue;
            best.score = tangent;
            best.point = {p[0]+eye[0],p[1]+eye[1],z};
        }
    }
    if (!(best.score * depth <= radius)) return std::nullopt;
    // 相邻投影边界给原目标留半个进退差，宽度不随远处的放大倍率继续增长。
    if (retained) best.score = std::max(0., best.score - (window.exit-window.enter)*.5/depth);
    return best;
}

} // namespace gametools::building
