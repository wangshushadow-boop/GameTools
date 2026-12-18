#include <gametools/building/placement.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>

namespace gametools::building {
namespace {

bool finite_point(const LocalPoint& point) {
    return std::ranges::all_of(point, [](double value) { return std::isfinite(value); });
}

bool valid_radius(double radius) {
    // 部分运行环境把次正规数视作零。按位区分合法的 -0 和负次正规半径。
    constexpr auto negative_zero = std::bit_cast<std::uint64_t>(-0.0);
    return std::isfinite(radius) && std::bit_cast<std::uint64_t>(radius) <= negative_zero;
}

bool connects(const Contact& contact) {
    return contact.supported && contact.required_type == contact.socket_type;
}

// 极接近的距离不能用容差判成平局。将有限 binary64 拆成带符号的整数尾数和
// 以 2^-1074 为单位的位移，直接累加平方差，避免减法、平方及求和的舍入误差。
struct Binary {
    std::uint64_t mantissa;
    unsigned shift;
    int sign;

    explicit Binary(double value) {
        static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
        const auto bits = std::bit_cast<std::uint64_t>(value);
        const auto exponent = static_cast<unsigned>((bits >> 52) & 0x7ff);
        constexpr auto leading = std::uint64_t{1} << 52;
        mantissa = (bits & (leading - 1)) | (exponent ? leading : 0);
        shift = exponent ? exponent - 1 : 0;
        sign = bits >> 63 ? -1 : 1;
    }
};

struct SquaredDifference {
    // 每个坐标最多 2098 位，三轴差值的平方和至多 4200 位。按 16 位分组，
    // 乘积加上未对齐的位移和系数后仍可用 int64_t 累加，最后统一进位。
    std::array<std::int64_t, (4200 + 15) / 16> digits{};

    void add_product(Binary a, Binary b, int coefficient) {
        if (!a.mantissa || !b.mantissa) return;
        const auto shift = a.shift + b.shift;
        const std::int64_t factor = coefficient * a.sign * b.sign * (1 << (shift % 16));
        auto start = shift / 16;
        for (auto x = a.mantissa; x; x >>= 16, ++start) {
            auto i = start;
            const auto part = factor * static_cast<std::int64_t>(x & 0xffff);
            for (auto y = b.mantissa; y; y >>= 16)
                digits[i++] += part * static_cast<std::int64_t>(y & 0xffff);
        }
    }

    int sign() const {
        std::int64_t carry = 0;
        bool nonzero = false;
        for (const auto digit : digits) {
            carry += digit;
            nonzero |= (carry & 0xffff) != 0;
            carry >>= 16; // C++20 有符号右移向下取整，负数的借位一直传到最高位。
        }
        return carry < 0 ? -1 : static_cast<int>(nonzero);
    }
};

// 首个有效候选与半径比较，之后与最佳候选比较。展开 (p - t)² 后可消去共同的 t²。
int exact_order(const PlacementRequest& request, const LocalPoint& point, const Candidate* best) {
    SquaredDifference difference;
    for (std::size_t i = 0; i < point.size(); ++i) {
        const Binary p(point[i]), t(request.target[i]);
        difference.add_product(p, p, 1);
        difference.add_product(p, t, -2);
        if (best) {
            const Binary b(best->position[i]);
            difference.add_product(b, b, -1);
            difference.add_product(b, t, 2);
        } else {
            difference.add_product(t, t, 1);
        }
    }
    if (!best) {
        const Binary radius(request.snap_radius);
        difference.add_product(radius, radius, -1);
    }
    return difference.sign();
}

} // namespace

PlacementPlan plan_placement(const PlacementRequest& request, std::span<const Candidate> candidates,
                             std::span<const SlotId> occupied) {
    using Status = PlacementStatus;
    if (!finite_point(request.target) || !valid_radius(request.snap_radius))
        return {Status::InvalidInput};
    if (request.orientation >= request.orientation_count ||
        std::ranges::any_of(candidates, [&](const Candidate& c) { return c.orientation >= request.orientation_count; }))
        return {Status::InvalidOrientation};

    // 复用同一块临时空间校验各自的 ID 集合，不在调用方的视图上排序。
    std::vector<std::uint64_t> ids;
    ids.reserve(std::max(candidates.size(), occupied.size()));
    const auto unique_ids = [&](auto entries, auto projection) {
        ids.clear();
        for (const auto& entry : entries) ids.push_back(std::invoke(projection, entry));
        std::ranges::sort(ids);
        return std::ranges::adjacent_find(ids) == ids.end();
    };
    if (!unique_ids(candidates, &Candidate::id)) return {Status::InvalidInput};

    const Candidate* best = nullptr;
    double limit = request.snap_radius * request.snap_radius;
    bool in_range = false;
    for (const auto& candidate : candidates) {
        if (!finite_point(candidate.position) || candidate.slots.empty() ||
            !unique_ids(candidate.slots, std::identity{}) || !unique_ids(candidate.contacts, &Contact::id))
            return {Status::InvalidInput};
        if (candidate.orientation != request.orientation) continue;

        const double x = candidate.position[0] - request.target[0];
        const double y = candidate.position[1] - request.target[1];
        const double z = candidate.position[2] - request.target[2];
        const double squared = x * x + y * y + z * z;
        // 每项经过减法、平方和最多两次加法。留出两侧的舍入余量，仅用它选择计算路径。
        // 若误差界本身可能下溢，或有平方溢出，也回到原始坐标精确比较。
        constexpr auto epsilon = std::numeric_limits<double>::epsilon();
        const double scale = std::max(squared, limit);
        const bool clear = std::isfinite(scale) && scale >= std::numeric_limits<double>::min() / epsilon &&
                           std::abs(squared - limit) > 16 * epsilon * scale;
        const int order = clear ? (squared < limit ? -1 : 1) : exact_order(request, candidate.position, best);
        if (order > 0) continue;
        in_range = true;
        if (!(request.can_anchor && candidate.ground_contact) &&
            !std::ranges::any_of(candidate.contacts, connects)) continue;
        if (!best || order < 0 || candidate.id < best->id) {
            best = &candidate;
            limit = squared;
        }
    }

    // 先锁定吸附位置。复核时该位置被抢占应拒绝，不能把请求改放到另一处。
    if (!unique_ids(occupied, std::identity{})) return {Status::InvalidInput};
    if (!best) return {in_range ? Status::Unsupported : Status::NoCandidate};
    for (const auto slot : best->slots) {
        if (std::ranges::binary_search(ids, slot)) return {Status::Occupied};
    }

    PlacementPlan plan{Status::Success};
    plan.candidate_id = best->id;
    plan.position = best->position;
    plan.orientation = best->orientation;
    plan.anchored = request.can_anchor && best->ground_contact;
    plan.slots.assign(best->slots.begin(), best->slots.end());
    std::ranges::sort(plan.slots);
    plan.joints.reserve(best->contacts.size());
    for (const auto& contact : best->contacts) {
        if (connects(contact)) plan.joints.push_back({contact.id, contact.node});
    }
    std::ranges::sort(plan.joints, {}, &Joint::id);
    return plan;
}

} // namespace gametools::building
