#pragma once
#include <gametools/math/geometry.hpp>
#include <gametools/math/polygon.hpp>
#include <limits>

namespace gametools::math {

namespace obb_detail {
template<class Ring, class P>
Ring rectangle(const P& low, const P& high, int axis, double level, bool positive) {
    const int u = (axis+1)%3, v = (axis+2)%3;
    P origin = low;
    origin[axis] = level;
    auto a = origin, b = origin, c = origin;
    a[u] = b[u] = high[u];
    c[v] = b[v] = high[v];
    if (!positive) std::swap(a,c);
    return {origin,a,b,c};
}
} // namespace obb_detail

// 轴对齐盒的矩形截面，法线朝指定轴的正向或负向。允许沿截面法线零厚度。
template<class Ring, class P>
[[nodiscard]] Ring axis_rectangle(const P& low, const P& high, int axis, double level, bool positive) {
    if (axis < 0 || axis > 2 || !std::isfinite(level) || level < low[axis] || level > high[axis]) return {};
    for (int d = 0; d < 3; ++d)
        if (!std::isfinite(low[d]) || !std::isfinite(high[d]) || low[d] > high[d]) return {};
    return obb_detail::rectangle<Ring>(low,high,axis,level,positive);
}

// 从局部盒生成六个外向矩形，依次为 -X、+X、-Y、+Y、-Z、+Z。
template<class P = std::array<double,3>, class Ring = std::vector<P>>
class Obb {
    std::array<ConvexFace<P,Ring>,6> faces_;

public:
    Obb(const P& low, const P& high) {
        for (int d = 0; d < 3; ++d)
            if (!std::isfinite(low[d]) || !std::isfinite(high[d]) || low[d] >= high[d]) return;
        for (int i = 0; i < 6; ++i) {
            const int axis = i/2;
            const bool positive = i%2 != 0;
            auto& face = faces_[i];
            face.normal[axis] = positive ? 1. : -1.;
            face.loop = obb_detail::rectangle<Ring>(low,high,axis,positive ? high[axis] : low[axis],positive);
        }
    }

    [[nodiscard]] bool empty() const { return polygon_storage<Ring>::size(faces_[0].loop) == 0; }
    [[nodiscard]] const auto& faces() const { return faces_; }

    // 两个映射使用同一刚体旋转，仅对顶点附加平移。多个查询复用变换后的面。
    template<class Position, class Direction>
    void transform(Position position, Direction direction) {
        if (empty()) return;
        for (auto& face : faces_) {
            face.normal = direction(face.normal);
            for (auto& p : face.loop) p = position(p);
        }
    }

    // 先检查六条面法线，再检查九条边叉积。投影端点相距恰好等于容差时仍视为分离。
    [[nodiscard]] bool penetrates(const Obb& other, double tolerance, double min_axis_squared) const {
        using namespace polygon_detail;
        if (empty() || other.empty() || !nonnegative(tolerance) ||
            !(min_axis_squared >= 0 && min_axis_squared < 1)) return false;
        const auto separates = [&](P axis) {
            const double squared = dot(axis,axis);
            if (squared <= min_axis_squared) return false;
            normalize(axis,squared);
            const auto project = [&](const Obb& box) {
                // 首对相对面包含全部八个角点。
                double low = std::numeric_limits<double>::max(), high = -low;
                for (int i = 0; i < 2; ++i)
                    for (const auto& p : box.faces_[i].loop) {
                        const double d = dot(axis,p);
                        low = std::min(low,d);
                        high = std::max(high,d);
                    }
                return std::pair{low,high};
            };
            const auto [amin,amax] = project(*this);
            const auto [bmin,bmax] = project(other);
            return amax <= bmin+tolerance || bmax <= amin+tolerance;
        };
        for (int i = 0; i < 6; i += 2)
            if (separates(faces_[i].normal) || separates(other.faces_[i].normal)) return false;
        for (int i = 0; i < 6; i += 2)
            for (int j = 0; j < 6; j += 2)
                if (separates(cross(faces_[i].normal,other.faces_[j].normal))) return false;
        return true;
    }

    // 原地保留盒内的凸轮廓。无效容差不改动输入。
    void clip(Ring& loop, double epsilon) const {
        if (!polygon_detail::nonnegative(epsilon)) return;
        if (empty()) {
            loop = Ring{};
            return;
        }
        for (const auto& face : faces_) {
            clip_halfspace(loop,face.normal,polygon_detail::dot(face.normal,face.loop[0]),epsilon);
            if (!polygon_storage<Ring>::size(loop)) return;
        }
    }

    // 双向裁面才能收齐交集的顶点，包括一盒完全包含另一盒的情况。仅接触也可能有边界。
    [[nodiscard]] std::optional<Aabb> intersection_bounds(const Obb& other, double epsilon) const {
        if (empty() || other.empty() || !polygon_detail::nonnegative(epsilon)) return {};
        std::optional<Aabb> bounds;
        const auto include = [&](const Obb& from, const Obb& to) {
            for (const auto& face : from.faces_) {
                auto loop = face.loop;
                to.clip(loop,epsilon);
                for (const auto& p : loop) {
                    if (!bounds) bounds = Aabb{{p[0],p[1],p[2]},{p[0],p[1],p[2]}};
                    for (int d = 0; d < 3; ++d) {
                        bounds->min[d] = std::min(bounds->min[d],p[d]);
                        bounds->max[d] = std::max(bounds->max[d],p[d]);
                    }
                }
            }
        };
        include(*this,other);
        include(other,*this);
        return bounds;
    }
};

} // namespace gametools::math
