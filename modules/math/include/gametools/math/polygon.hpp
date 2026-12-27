#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace gametools::math {

// 轮廓按边界顺序存三维点，不重复首点。点支持 [0..2] 和 {x,y,z}，例如 std::array<double,3>。
// 自定义连续容器只需适配长度和追加操作，无需把整个轮廓转换成另一种点集。
template<class Ring>
struct polygon_storage {
    static auto size(const Ring& ring) { return ring.size(); }
    static void append(Ring& ring, const auto& point) { ring.push_back(point); }
};

namespace polygon_detail {
template<class P> double dot(const P& a, const P& b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}
template<class P> P delta(const P& a, const P& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
template<class P> P cross(const P& a, const P& b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
inline bool nonnegative(double x) { return x >= 0 && std::isfinite(x); }
template<class P> bool valid_normal(const P& n) {
    const double d = dot(n,n);
    return d > 0 && std::isfinite(d);
}
template<class P> double length(const P& v) { return std::sqrt(dot(v,v)); }
template<class P> void normalize(P& v, double squared) {
    const double scale = 1./std::sqrt(squared);
    for (int d = 0; d < 3; ++d) v[d] *= scale;
}
} // namespace polygon_detail

// 按 dot(normal,p) <= limit 原地裁剪凸轮廓。容差带内的点两侧共享，outside 可省略。
template<class Ring, class P>
void clip_halfspace(Ring& ring, P normal, double limit, double epsilon, Ring* outside = nullptr) {
    using Storage = polygon_storage<Ring>;
    using namespace polygon_detail;
    if (outside == &ring) return;
    if (outside) *outside = Ring{};
    const auto count = Storage::size(ring);
    if (!count || !valid_normal(normal) || !std::isfinite(limit) || !nonnegative(epsilon)) return;
    Ring inside;
    P a = ring[count-1];
    double da = dot(a,normal)-limit;
    for (const auto& b : ring) {
        const double db = dot(b,normal)-limit;
        if ((da < -epsilon && db > epsilon) || (da > epsilon && db < -epsilon)) {
            const double t = da/(da-db);
            const P cut{a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t, a[2]+(b[2]-a[2])*t};
            Storage::append(inside,cut);
            if (outside) Storage::append(*outside,cut);
        }
        if (db <= epsilon) Storage::append(inside,b);
        if (outside && db >= -epsilon) Storage::append(*outside,b);
        a = b;
        da = db;
    }
    ring = std::move(inside);
}

// 沿单位法线投影的有向面积。反向绕序时面积变号，形心不变。退化时两者为零。
template<class Ring, class P>
[[nodiscard]] double signed_area(const Ring& ring, const P& normal, P* centroid = nullptr) {
    using namespace polygon_detail;
    auto count = polygon_storage<Ring>::size(ring);
    double area = 0;
    P moment{0.,0.,0.};
    if (count >= 3 && valid_normal(normal)) {
        const auto& a = ring[0];
        for (decltype(count) i = 2; i < count; ++i) {
            const auto& b = ring[i-1];
            const auto& c = ring[i];
            const double weight = .5*dot(normal,cross(delta(b,a),delta(c,a)));
            area += weight;
            if (centroid)
                for (int d = 0; d < 3; ++d) moment[d] += (a[d]+b[d]+c[d])*(weight/3.);
        }
    }
    if (centroid) {
        const double scale = area == 0 ? 0 : 1./area;
        *centroid = {moment[0]*scale,moment[1]*scale,moment[2]*scale};
    }
    return area;
}

// 单位外法线与按右手定则绕行的平面凸轮廓。
template<class P, class Ring = std::vector<P>>
struct ConvexFace {
    P normal{0.,0.,0.};
    Ring loop;

    // 仅检查投影是否在边界内，点到平面的距离由调用方另行约束。
    [[nodiscard]] bool contains_projection(const P& point, double tolerance) const {
        using namespace polygon_detail;
        const auto count = polygon_storage<Ring>::size(loop);
        if (count < 3 || !valid_normal(normal) || !nonnegative(tolerance)) return false;
        auto prev = loop[count-1];
        for (const auto& p : loop) {
            const auto out = cross(delta(p,prev),normal);
            if (!(dot(delta(point,prev),out) <= tolerance*length(out))) return false;
            prev = p;
        }
        return true;
    }
};

// 两个相向凸面共面时，按第一个面的绕序返回交集。面积下限由调用方决定。
template<class P, class Ring>
[[nodiscard]] Ring intersect_opposed_faces(const ConvexFace<P,Ring>& a, const ConvexFace<P,Ring>& b,
                                          double normal_slack, double plane_tolerance,
                                          double clip_epsilon, double min_edge_squared) {
    using namespace polygon_detail;
    using Storage = polygon_storage<Ring>;
    if (!(normal_slack >= 0 && normal_slack < 1) || !(dot(a.normal,b.normal) <= -1.+normal_slack) ||
        !nonnegative(plane_tolerance) || !nonnegative(clip_epsilon) || !nonnegative(min_edge_squared)) return {};
    const auto count = Storage::size(b.loop);
    if (Storage::size(a.loop) < 3 || count < 3 || !valid_normal(a.normal) || !valid_normal(b.normal)) return {};
    const double plane = dot(a.normal,a.loop[0]);
    for (const auto& p : b.loop)
        if (!(std::abs(dot(a.normal,p)-plane) <= plane_tolerance)) return {};

    auto result = a.loop;
    auto prev = b.loop[count-1];
    for (const auto& p : b.loop) {
        auto out = cross(delta(p,prev),b.normal);
        prev = p;
        const double squared = dot(out,out);
        if (squared == 0 || squared < min_edge_squared) continue;
        normalize(out,squared);
        clip_halfspace(result,out,dot(out,p),clip_epsilon);
        if (Storage::size(result) < 3) return {};
    }
    return result;
}

// 三维轮廓共用一段正长度的边。两端到直线的距离允许等于容差，投影重叠长度必须严格大于容差。
template<class Ring>
[[nodiscard]] bool share_edge(const Ring& a, const Ring& b, double tolerance, double min_edge_squared) {
    using namespace polygon_detail;
    using Storage = polygon_storage<Ring>;
    const auto na = Storage::size(a), nb = Storage::size(b);
    if (na < 3 || nb < 3 || !nonnegative(tolerance) || !nonnegative(min_edge_squared)) return false;
    auto x = a[na-1];
    for (const auto& y : a) {
        auto axis = delta(y,x);
        const double squared = dot(axis,axis);
        if (squared > 0 && squared >= min_edge_squared) {
            const double extent = std::sqrt(squared);
            normalize(axis,squared);
            auto u = delta(b[nb-1],x);
            bool on_line = length(cross(u,axis)) <= tolerance;
            for (const auto& point : b) {
                const auto v = delta(point,x);
                const bool next_on_line = length(cross(v,axis)) <= tolerance;
                if (on_line && next_on_line) {
                    const double p = dot(u,axis), q = dot(v,axis);
                    if (std::min(extent,std::max(p,q))-std::max(0.,std::min(p,q)) > tolerance) return true;
                }
                u = v;
                on_line = next_on_line;
            }
        }
        x = y;
    }
    return false;
}

// 短边默认使本次扣减无效。明确允许省略约束时，仅用其余边的半平面裁剪。
enum class ShortEdges { Reject, Skip };

// 沿单位法线从各正向凸片中扣除凸裁片。返回裁片自身的有效投影面积，与区域是否已覆盖无关。
template<class Ring, class P>
double subtract_convex(std::vector<Ring>& regions, const Ring& cutter, P normal,
                       double epsilon, double min_area, double min_edge_squared,
                       ShortEdges short_edges = ShortEdges::Reject) {
    using namespace polygon_detail;
    using Storage = polygon_storage<Ring>;
    if (!nonnegative(epsilon) || !nonnegative(min_area) || !nonnegative(min_edge_squared)) return 0.;
    const double area = signed_area(cutter,normal);
    if (!(area > min_area) || !std::isfinite(area)) return 0.;
    if (regions.empty()) return area;

    // 在改动区域列表前算好裁片边界，每个区域复用同一组平面。
    struct Plane { P axis; double limit; };
    std::vector<Plane> planes;
    const auto count = Storage::size(cutter);
    planes.reserve(count);
    P prev = cutter[count-1];
    for (const auto& p : cutter) {
        auto axis = cross(delta(p,prev),normal);
        prev = p;
        const double squared = dot(axis,axis);
        if (squared <= min_edge_squared) {
            if (squared > 0 && short_edges == ShortEdges::Reject) return area;
            continue;
        }
        normalize(axis,squared);
        planes.push_back({axis,dot(axis,p)});
    }
    if (planes.empty()) return area;
    for (auto i = regions.size(); i-- > 0;) {
        const auto before = regions.size();
        auto inside = regions[i];
        for (const auto& plane : planes) {
            Ring outside;
            clip_halfspace(inside,plane.axis,plane.limit,epsilon,&outside);
            if (signed_area(outside,normal) > min_area) regions.push_back(std::move(outside));
            if (Storage::size(inside) < 3) break;
        }
        // 无有效交集时撤销切分，保留原轮廓和顺序。新增的外侧片不再参与本轮裁剪。
        if (signed_area(inside,normal) > min_area) {
            if (i != regions.size()-1) regions[i] = std::move(regions.back());
            regions.pop_back();
        } else regions.resize(before);
    }
    return area;
}

} // namespace gametools::math
