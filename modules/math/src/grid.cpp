#include <gametools/math/grid.hpp>
#include <gametools/math/vector_ops.hpp>
#include <gametools/math/rotation.hpp>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace gametools::math {
namespace {

// 用实际格面到原端点的距离复核，避免先加余量再除以边长的舍入漏掉相切块。
std::optional<std::int64_t> last_key(double point, double edge, double margin) noexcept {
    const double scaled = (point + margin) / edge;
    // 保证键及相邻格面可用 double 区分，且转整数、求差和枚举自增都安全。
    if (!(std::abs(scaled) < 0x1p52)) return std::nullopt;
    auto key = static_cast<std::int64_t>(std::floor(scaled));
    if (static_cast<double>(key) * edge - point > margin) --key;
    else if (static_cast<double>(key + 1) * edge - point <= margin) ++key;
    if (!std::isfinite(static_cast<double>(key + 1) * edge)) return std::nullopt;
    return key;
}

// 编辑只枚举与窗口有体积交叠的格子，排除紧贴窗口外侧的格子。
bool edit_axis(GridRange& range, int d, const Aabb& window, double step, double margin) noexcept {
    const auto first = last_key(window.min[d], step, margin);
    const auto last = last_key(-window.max[d], step, margin);
    if (!first || !last) return false;
    range.min[d] = *first;
    range.max[d] = -*last - 1;
    return true;
}

struct SweepFrame {
    std::array<double, 3> normal, path;
    double length_squared;
    Aabb region;
};

std::optional<SweepFrame> project(const CylinderSweep& tool) noexcept {
    const auto n = normalized(Vec3{tool.axis[0], tool.axis[1], tool.axis[2]});
    if (!n || !(tool.radius > 0) || !std::isnormal(tool.radius*tool.radius) ||
        !(tool.depth > 0) || !std::isfinite(tool.depth)) return std::nullopt;
    SweepFrame frame;
    frame.normal = {n->x, n->y, n->z};
    frame.path = vector_ops::subtract(tool.end, tool.start);
    const auto& axis = frame.normal;
    const double offset = vector_ops::dot(frame.path, axis);
    for (int d = 0; d < 3; ++d) {
        frame.path[d] -= offset*axis[d];
        // 圆盘沿坐标轴的投影半宽，叠加路径位移和单向钻入深度。
        const double reach = tool.radius*std::hypot(axis[(d+1)%3], axis[(d+2)%3]);
        const double advance = tool.depth*axis[d];
        frame.region.min[d] = tool.start[d]+std::min(0., frame.path[d])+std::min(0., advance)-reach;
        frame.region.max[d] = tool.start[d]+std::max(0., frame.path[d])+std::max(0., advance)+reach;
    }
    frame.length_squared = vector_ops::dot(frame.path, frame.path);
    if (!frame.region.valid() || !std::isfinite(frame.length_squared)) return std::nullopt;
    return frame;
}

} // namespace

std::optional<std::size_t> GridRange::cell_count(std::size_t limit) const noexcept {
    for (int d = 0; d < 3; ++d)
        if (max[d] < min[d]) return 0;
    std::size_t count = 1;
    for (int d = 0; d < 3; ++d) {
        // 支持跨零的完整有符号键域，在加一之前检查预算。
        const auto span = static_cast<std::uint64_t>(max[d]) - static_cast<std::uint64_t>(min[d]);
        if (span >= limit / count) return std::nullopt;
        count *= static_cast<std::size_t>(span) + 1;
    }
    return count;
}

std::optional<GridRange> grid_range(const Aabb& bounds, double edge, double margin) noexcept {
    if (!bounds.valid() || !std::isfinite(edge) || edge <= 0 ||
        !std::isfinite(margin) || margin < 0) return std::nullopt;
    GridRange result;
    for (int d = 0; d < 3; ++d) {
        // 反向取最大键，等价于 ceil((min - margin) / edge) - 1，相切时保留左块。
        const auto reversed = last_key(-bounds.min[d], edge, margin);
        const auto last = last_key(bounds.max[d], edge, margin);
        if (!reversed || !last) return std::nullopt;
        result.min[d] = -*reversed - 1;
        result.max[d] = *last;
    }
    return result;
}

bool query_grid_sphere(std::array<double, 3> center, double radius, double edge,
                       std::size_t max_candidates, std::vector<GridHit>& hits) {
    if (!std::isfinite(radius) || radius < 0) return false;
    const double squared = radius * radius;
    if (radius > 0 && !std::isnormal(squared)) return false;
    const auto range = grid_range({center, center}, edge, radius);
    if (!range) return false;

    const auto count = range->cell_count(max_candidates);
    if (!count || *count > hits.max_size()) return false;
    hits.reserve(*count);
    hits.clear();
    for (auto x = range->min[0]; x <= range->max[0]; ++x)
        for (auto y = range->min[1]; y <= range->max[1]; ++y)
            for (auto z = range->min[2]; z <= range->max[2]; ++z) {
                const GridKey key{x, y, z};
                Aabb box;
                for (int d = 0; d < 3; ++d) {
                    box.min[d] = static_cast<double>(key[d]) * edge;
                    box.max[d] = static_cast<double>(key[d] + 1) * edge;
                }
                const double distance = box.distance_squared(center);
                if (distance <= squared) hits.push_back({key, distance});
            }
    return true;
}

std::optional<std::vector<Aabb>> enclosed_grid_boxes(const Aabb& bounds, const Aabb& cutter,
                                                      Quat cutter_to_local, double step, std::size_t max_cells) {
    const auto q = normalized(cutter_to_local);
    if (!q || !bounds.valid() || !cutter.valid() || !std::isfinite(step) || step <= 0) return std::nullopt;
    std::array<double, 3> center{}, half{}, reach{};
    std::array<std::array<double, 3>, 3> axes{};
    bool aligned = true;
    for (int i = 0; i < 3; ++i) {
        center[i] = std::midpoint(cutter.min[i], cutter.max[i]);
        half[i] = std::midpoint(-cutter.min[i], cutter.max[i]);
        if (half[i] <= 0 || bounds.min[i] == bounds.max[i]) return std::vector<Aabb>{};
        axes[i][i] = 1;
        axes[i] = rotate_unit(*q, axes[i]);
        for (int d = 0; d < 3; ++d) {
            auto& a = axes[i][d];
            if (std::abs(a) < 1.e-14) a = 0;
            else if (std::abs(std::abs(a)-1) < 1.e-14) a = std::copysign(1., a);
            else aligned = false;
            reach[d] += std::abs(a) * half[i];
        }
    }

    // 向内取整，只允许材料自身边界截短格子。正交旋转和斜切使用相同的格点容差。
    const double epsilon = step * 1.e-8;
    const auto crop = [&](int d, double& low, double& high) {
        low = low <= bounds.min[d]+epsilon ? bounds.min[d] : std::ceil((low-epsilon)/step)*step;
        high = high >= bounds.max[d]-epsilon ? bounds.max[d] : std::floor((high+epsilon)/step)*step;
        return high > low;
    };
    std::vector<Aabb> result;
    Aabb window;
    GridRange range;
    for (int d = 0; d < 3; ++d) {
        window.min[d] = center[d]-reach[d];
        window.max[d] = center[d]+reach[d];
        if (!std::isfinite(window.min[d]) || !std::isfinite(window.max[d])) return std::nullopt;
        if (!crop(d, window.min[d], window.max[d])) return result;
        if (!edit_axis(range, d, window, step, epsilon)) return std::nullopt;
    }
    const auto count = range.cell_count(max_cells);
    if (!count || *count > result.max_size()) return std::nullopt;
    if (!*count) return result;
    if (aligned) return std::vector<Aabb>{window};

    // 每列固定 XY 截面，沿三个刀轴分别投影。扣除截面半宽后，剩余约束是 Z 上的三个区间。
    for (auto x = range.min[0]; x <= range.max[0]; ++x)
        for (auto y = range.min[1]; y <= range.max[1]; ++y) {
            Aabb column = window;
            const GridKey key{x, y, 0};
            for (int d = 0; d < 2; ++d) {
                if (key[d] != range.min[d]) column.min[d] = static_cast<double>(key[d])*step;
                if (key[d] != range.max[d]) column.max[d] = static_cast<double>(key[d]+1)*step;
            }
            const double cx = std::midpoint(column.min[0], column.max[0]);
            const double cy = std::midpoint(column.min[1], column.max[1]);
            double& low = column.min[2];
            double& high = column.max[2];
            for (int i = 0; i < 3; ++i) {
                const auto [u, v, w] = axes[i];
                const double room = half[i] - std::abs(u)*(column.max[0]-cx) - std::abs(v)*(column.max[1]-cy);
                const double offset = u*(cx-center[0]) + v*(cy-center[1]);
                if (!std::isfinite(room) || !std::isfinite(offset)) return std::nullopt;
                if (room < -epsilon || (w == 0 && std::abs(offset) > room+epsilon)) {
                    high = low;
                    break;
                }
                if (w == 0) continue;
                const double shift = w > 0 ? offset : -offset;
                low = std::max(low, center[2] + (-room-shift)/std::abs(w));
                high = std::min(high, center[2] + (room-shift)/std::abs(w));
            }
            if (high > low && crop(2, low, high)) result.push_back(column);
        }
    result.resize(merge_full_faces(result).size());
    return result;
}

std::optional<Aabb> CylinderSweep::bounds() const noexcept {
    const auto frame = project(*this);
    if (!frame) return std::nullopt;
    return frame->region;
}

template<class Inside>
static std::optional<std::vector<Aabb>> convex_cells(const Aabb& bounds, const Aabb& region,
    double step, std::size_t max_cells, Inside inside) {
    if (!bounds.valid() || !region.valid() || !(step > 0) || !std::isfinite(step)) return std::nullopt;
    std::vector<Aabb> result;
    const auto window = bounds.volume_intersection(region);
    if (!window) return result;
    GridRange range;
    for (int d = 0; d < 3; ++d)
        if (!edit_axis(range, d, *window, step, 0)) return std::nullopt;
    const auto count = range.cell_count(max_cells);
    if (!count || *count > result.max_size()) return std::nullopt;
    if (!*count) return result;

    // 仅用毛坯裁切边格，格心不随笔刷位置变化。凸体与每列相交至多产生一段。
    const auto cell = [&](int d, std::int64_t key) {
        return std::pair{std::max(bounds.min[d], static_cast<double>(key)*step),
                         std::min(bounds.max[d], static_cast<double>(key+1)*step)};
    };
    for (auto x = range.min[0]; x <= range.max[0]; ++x) {
        const auto [x0, x1] = cell(0, x);
        for (auto y = range.min[1]; y <= range.max[1]; ++y) {
            const auto [y0, y1] = cell(1, y);
            Aabb run{{x0, y0, 0}, {x1, y1, 0}};
            for (auto z = range.min[2]; z <= range.max[2]; ++z) {
                const auto [z0, z1] = cell(2, z);
                if (inside(Aabb{{x0,y0,z0},{x1,y1,z1}})) {
                    if (run.min[2] == run.max[2]) run.min[2] = z0;
                    run.max[2] = z1;
                } else if (run.max[2] > run.min[2]) break;
            }
            if (run.max[2] > run.min[2]) result.push_back(run);
        }
    }
    result.resize(merge_full_faces(result).size());
    return result;
}

std::optional<std::vector<Aabb>> sphere_grid_boxes(const Aabb& bounds, std::array<double,3> center,
                                                   double radius, double step, std::size_t max_cells) {
    const double squared = radius*radius;
    if (!(radius > 0) || !(squared > 0) || !std::isfinite(squared)) return std::nullopt;
    return convex_cells(bounds,Aabb{center,center}.expanded(radius),step,max_cells,
        [&](const Aabb& box) { return box.distance_squared(center) < squared; });
}

std::optional<std::vector<Aabb>> sweep_grid_boxes(const Aabb& bounds, const CylinderSweep& tool,
                                                  double step, std::size_t max_cells) {
    const auto frame = project(tool);
    if (!frame) return std::nullopt;
    const double epsilon = std::min({step, tool.radius, tool.depth})*1.e-8;
    const double radius = tool.radius+epsilon;
    if (!std::isfinite(radius*radius)) return std::nullopt;
    return convex_cells(bounds,frame->region,step,max_cells,[&](const Aabb& box) {
        std::array<double,3> point;
        for (int d = 0; d < 3; ++d) point[d] = std::midpoint(box.min[d],box.max[d]);
        using vector_ops::dot;
        auto v = vector_ops::subtract(point, tool.start);
        const double height = dot(v, frame->normal);
        if (height < -epsilon || height >= tool.depth-epsilon) return false;
        for (int d = 0; d < 3; ++d) v[d] -= height*frame->normal[d];
        const double t = frame->length_squared > 0 ?
            std::clamp(dot(v, frame->path)/frame->length_squared, 0., 1.) : 0.;
        for (int d = 0; d < 3; ++d) v[d] -= t*frame->path[d];
        return dot(v, v) <= radius*radius;
    });
}

} // namespace gametools::math
