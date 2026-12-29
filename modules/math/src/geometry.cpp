#include <gametools/math/geometry.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace gametools::math {
namespace {

bool finite3(const std::array<double, 3>& v) noexcept {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

bool solid(const Aabb& box, double min_side = 0) noexcept {
    for (int d = 0; d < 3; ++d)
        if (box.max[d] <= box.min[d] || box.max[d] - box.min[d] < min_side) return false;
    return true;
}

bool valid_solids(std::span<const Aabb> boxes) noexcept {
    for (const auto& box : boxes)
        if (!box.valid() || !solid(box)) return false;
    return true;
}

bool face_contact(const Aabb& a, const Aabb& b, double max_gap) noexcept {
    int overlaps = 0;
    for (int d = 0; d < 3; ++d) {
        const double length = std::min(a.max[d], b.max[d]) - std::max(a.min[d], b.min[d]);
        if (length < -max_gap) return false;
        if (length > 0) ++overlaps;
    }
    return overlaps >= 2;
}

} // namespace

bool Aabb::valid() const noexcept {
    return finite3(min) && finite3(max) && min[0] <= max[0] && min[1] <= max[1] && min[2] <= max[2];
}

bool Aabb::intersects(const Aabb& other) const noexcept {
    return valid() && other.valid() && intersects_valid(other);
}

std::optional<Aabb> Aabb::volume_intersection(const Aabb& other, double min_depth) const noexcept {
    if (!valid() || !other.valid() || !(min_depth >= 0)) return std::nullopt;
    Aabb result;
    for (int d = 0; d < 3; ++d) {
        result.min[d] = std::max(min[d], other.min[d]);
        result.max[d] = std::min(max[d], other.max[d]);
        if (result.max[d] - result.min[d] <= min_depth) return std::nullopt;
    }
    return result;
}

double Aabb::distance_squared(std::array<double, 3> point) const noexcept {
    if (!valid() || !finite3(point)) return std::numeric_limits<double>::infinity();
    double sum = 0;
    for (int d = 0; d < 3; ++d) {
        const double gap = point[d] - std::clamp(point[d], min[d], max[d]);
        sum += gap * gap;
    }
    return sum;
}

std::optional<AabbDifference> subtract_aabb(Aabb source, const Aabb& cutter,
                                            double min_depth, double min_side) noexcept {
    if (!source.valid() || !cutter.valid() || !std::isfinite(min_depth) || min_depth < 0 ||
        !std::isfinite(min_side) || min_side < 0) return std::nullopt;
    AabbDifference result;
    const auto keep = [&](const Aabb& box) {
        if (solid(box, min_side)) result.pieces[result.count++] = box;
    };
    const auto cut = source.volume_intersection(cutter, min_depth);
    if (!cut) {
        keep(source);
        return result;
    }
    result.cut = true;
    // 每剥出一对余料就收窄下一轴的范围，避免重复保留棱角处的体积。
    for (int d = 0; d < 3; ++d) {
        auto low = source;
        low.max[d] = cut->min[d];
        keep(low);
        auto high = source;
        high.min[d] = cut->max[d];
        keep(high);
        source.min[d] = cut->min[d];
        source.max[d] = cut->max[d];
    }
    return result;
}

std::optional<SolidDifference> subtract_solid(std::span<const Aabb> source, std::span<const Aabb> cutters,
                                               std::size_t max_pieces, double min_depth, double min_side) {
    if (source.size() > max_pieces || !valid_solids(source) || !valid_solids(cutters) ||
        !std::isfinite(min_depth) || min_depth < 0 || !std::isfinite(min_side) || min_side < 0)
        return std::nullopt;
    SolidDifference result;
    result.pieces.assign(source.begin(), source.end());
    std::vector<Aabb> next;
    for (const auto& tool : cutters) {
        next.clear();
        if (result.pieces.empty()) break;
        for (const auto& box : result.pieces) {
            const auto diff = subtract_aabb(box, tool, min_depth, min_side);
            if (!diff) return std::nullopt;
            // 最小边长只过滤新切出的碎屑，其他位置的薄片保持不变。
            if (!diff->cut) {
                if (next.size() == max_pieces) return std::nullopt;
                next.push_back(box);
                continue;
            }
            if (diff->count > max_pieces-next.size()) return std::nullopt;
            next.insert(next.end(), diff->pieces.begin(), diff->pieces.begin()+diff->count);
            result.cut = true;
        }
        result.pieces.swap(next);
    }
    if (result.cut) result.pieces.resize(merge_full_faces(result.pieces).size());
    return result;
}

std::optional<double> solid_volume(std::span<const Aabb> boxes, const Aabb& bounds, double tolerance) noexcept {
    if (!bounds.valid() || !solid(bounds) || !std::isfinite(tolerance) || tolerance < 0 ||
        !valid_solids(boxes)) return std::nullopt;
    double volume = 0;
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const auto& box = boxes[i];
        for (int d = 0; d < 3; ++d)
            if (box.min[d] < bounds.min[d]-tolerance || box.max[d] > bounds.max[d]+tolerance)
                return std::nullopt;
        for (const auto& other : boxes.first(i))
            if (box.volume_intersection(other,tolerance)) return std::nullopt;
        const double amount = box.volume();
        if (!(amount > 0) || !std::isfinite(amount+volume)) return std::nullopt;
        volume += amount;
    }
    return volume;
}

bool covers_solid(std::span<const Aabb> outer, std::span<const Aabb> inner, double relative_error) noexcept {
    if (!(relative_error >= 0 && relative_error < 1) || !valid_solids(outer) || !valid_solids(inner)) return false;
    for (const auto& box : inner) {
        const double volume = box.volume();
        if (!(volume > 0) || !std::isfinite(volume)) return false;
        double covered = 0;
        for (const auto& region : outer)
            if (const auto hit = box.volume_intersection(region)) covered += hit->volume();
        if (std::abs(covered-volume) > relative_error*volume) return false;
    }
    return true;
}

std::span<Aabb> merge_full_faces(std::span<Aabb> boxes) noexcept {
    if (!valid_solids(boxes)) return {};
    for (int d = 0; d < 3; ++d) {
        const int u = (d + 1) % 3, v = (d + 2) % 3;
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            auto& a = boxes[i];
            for (std::size_t j = boxes.size(); j > i + 1;) {
                const auto& b = boxes[--j];
                if (a.min[u] != b.min[u] || a.max[u] != b.max[u] ||
                    a.min[v] != b.min[v] || a.max[v] != b.max[v] ||
                    (a.min[d] != b.max[d] && a.max[d] != b.min[d])) continue;
                a.min[d] = std::min(a.min[d], b.min[d]);
                a.max[d] = std::max(a.max[d], b.max[d]);
                boxes[j] = boxes.back();
                boxes = boxes.first(boxes.size() - 1);
            }
        }
    }
    return boxes;
}

std::span<Aabb> partition_face_component(std::span<Aabb> boxes, double max_gap) noexcept {
    if (boxes.empty() || !std::isfinite(max_gap) || max_gap < 0 || !valid_solids(boxes)) return {};
    // 前缀兼作队列，未访问的盒保留在尾部。
    std::size_t count = 1;
    for (std::size_t i = 0; i < count && count < boxes.size(); ++i)
        for (std::size_t j = count; j < boxes.size(); ++j)
            if (face_contact(boxes[i], boxes[j], max_gap)) std::swap(boxes[count++], boxes[j]);
    return boxes.first(count);
}

std::optional<std::size_t> label_face_components(std::span<const Aabb> boxes, std::span<std::size_t> labels,
                                                 double max_gap) noexcept {
    const auto n = boxes.size();
    if (labels.size() < n || !std::isfinite(max_gap) || max_gap < 0 || !valid_solids(boxes)) return std::nullopt;
    // n 表示未访问。入队时借标签保存下一项下标，出队时写入最终编号。
    std::ranges::fill(labels.first(n), n);
    std::size_t count = 0;
    for (std::size_t seed = 0; seed < n; ++seed) {
        if (labels[seed] != n) continue;
        auto head = seed, tail = seed;
        labels[seed] = seed;
        for (;;) {
            for (std::size_t j = seed + 1; j < n; ++j) {
                if (labels[j] != n || !face_contact(boxes[head], boxes[j], max_gap)) continue;
                labels[tail] = j;
                labels[j] = j;
                tail = j;
            }
            const auto next = labels[head];
            labels[head] = count;
            if (head == tail) break;
            head = next;
        }
        ++count;
    }
    return count;
}

std::optional<double> segment_sphere_entry(std::array<double, 3> center_from_start,
                                           std::array<double, 3> unit_direction,
                                           double length, double radius) noexcept {
    if (!finite3(center_from_start) || !finite3(unit_direction) || unit_direction == std::array<double, 3>{} ||
        !std::isfinite(length) || !std::isfinite(radius) || length < 0 || radius < 0) return std::nullopt;
    if (length == 0) {
        if (std::hypot(center_from_start[0], center_from_start[1], center_from_start[2]) <= radius) return 0.;
        return std::nullopt;
    }
    double along = 0;
    for (int d = 0; d < 3; ++d) along += center_from_start[d] * unit_direction[d];
    if (!std::isfinite(along) || along < -radius || along > length + radius) return std::nullopt;
    double offset_squared = 0;
    for (int d = 0; d < 3; ++d) {
        const double offset = center_from_start[d] - unit_direction[d] * along;
        offset_squared += offset * offset;
    }
    const double disc = radius * radius - offset_squared;
    if (!std::isfinite(disc) || disc < 0) return std::nullopt;
    const double half = std::sqrt(disc);
    const double hit = std::max(0., along - half);
    if (along + half < 0 || hit > length) return std::nullopt;
    return hit;
}

} // namespace gametools::math
