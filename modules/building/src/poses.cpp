#include "rigid_math.hpp"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace gametools::building {
namespace {

struct Entry {
    std::pair<LocalPoint, std::uint64_t> key;
    const PoseMember* member;
    std::size_t matched = 0;
};

// 中心与规格只筛候选。把实体转入对方自身的坐标系，核对三轴尺寸和有向接点。
bool equivalent(const PoseMember& a, const PoseMember& b, math::Quat spin, double tolerance) {
    if (a.directed != b.directed || a.start != b.start) return false;
    const auto relative = math::multiply(math::conjugate(detail::quat(b.pose.rotation)),
                                         math::multiply(spin, detail::quat(a.pose.rotation)));
    if (a.directed && math::rotate_unit(relative, {0, 0, 1})[2] < 1.-1.e-6) return false;
    const auto extent = detail::rotated_half(relative, a.half);
    for (int d = 0; d < 3; ++d)
        if (!(std::abs(extent[d]-b.half[d]) <= tolerance)) return false;
    if (a.regions.size() != b.regions.size()) return false;
    // 毛坯对称不代表切口也对称。无法确认余盒等价时保留该姿态。
    for (const auto& box : a.regions) {
        const auto center = math::rotate_unit(relative,box.center);
        const auto half = detail::rotated_half(relative,box.half);
        if (std::ranges::none_of(b.regions,[&](const LocalBox& other) {
            for (int d = 0; d < 3; ++d)
                if (std::abs(center[d]-other.center[d]) > tolerance ||
                    std::abs(half[d]-other.half[d]) > tolerance) return false;
            return true;
        })) return false;
    }
    return true;
}

bool symmetric(std::vector<Entry>& entries, std::size_t turn, double tolerance) {
    const auto spin = math::orthogonal_rotation(turn);
    for (const auto& a : entries) {
        const auto key = std::pair{math::rotate_orthogonal(turn, a.key.first), a.key.second};
        const auto candidates = std::ranges::equal_range(entries, key, {}, &Entry::key);
        // 同心交叉时每件只能匹配一次。轮次标记免去逐次清空。
        const auto match = std::ranges::find_if(candidates, [&](const Entry& b) {
            return b.matched != turn && equivalent(*a.member, *b.member, spin, tolerance);
        });
        if (match == candidates.end()) return false;
        match->matched = turn;
    }
    return true;
}

} // namespace

std::uint32_t distinct_poses(std::span<const PoseMember> members, std::span<const std::uint8_t> order,
                             double tolerance) {
    if (order.size() != math::orthogonal_count ||
        !std::isfinite(tolerance) || tolerance <= 0) return 0;
    std::uint32_t visited = 0;
    for (auto i : order) {
        if (i >= math::orthogonal_count || (visited & (1u << i))) return 0;
        visited |= 1u << i;
    }

    // 消除整体平移后只舍入一次。用浮点格号做带符号轴置换，避免转整数溢出。
    const auto origin = detail::group_center(members);
    if (!origin) return 0;
    std::vector<Entry> entries;
    entries.reserve(members.size());
    for (const auto& m : members) {
        LocalPoint cell;
        for (int d = 0; d < 3; ++d) {
            cell[d] = std::round((m.pose.center[d]-(*origin)[d])/tolerance);
            if (!std::isfinite(cell[d])) return 0;
        }
        entries.push_back({{cell, m.kind}, &m});
    }
    std::ranges::sort(entries, {}, &Entry::key);

    // 若 S 保持原构件不变，则 R 和 R*S 等价。按调用方顺序只保留首次遇到的代表。
    std::array<std::size_t, math::orthogonal_count> symmetries;
    std::size_t count = 0;
    for (std::size_t i = 0; i < math::orthogonal_count; ++i)
        if (i == 0 || symmetric(entries, i, tolerance)) symmetries[count++] = i;
    std::uint32_t result = 0, covered = 0;
    for (auto i : order) {
        if (covered & (1u << i)) continue;
        result |= 1u << i;
        for (std::size_t j = 0; j < count; ++j) covered |= 1u << math::compose_orthogonal(i, symmetries[j]);
    }
    return result;
}

} // namespace gametools::building
