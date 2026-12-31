#pragma once
#include <cmath>

namespace gametools::math::vector_ops {

// 三轴点支持下标读取和 {x,y,z} 构造，建造、球面和裁剪共用同一运算顺序。
template<class P> bool finite(const P& a) {
    return std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2]);
}
template<class P> P add(const P& a, const P& b) {
    return {a[0]+b[0], a[1]+b[1], a[2]+b[2]};
}
template<class P> P scale(const P& a, double s) {
    return {a[0]*s, a[1]*s, a[2]*s};
}
template<class P> double dot(const P& a, const P& b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}
template<class P> P subtract(const P& a, const P& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
template<class P> constexpr P cross(const P& a, const P& b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
template<class P> double length(const P& v) { return std::sqrt(dot(v,v)); }

} // namespace gametools::math::vector_ops
