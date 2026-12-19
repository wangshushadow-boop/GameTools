#include <gametools/destruction/damage.hpp>
#include <algorithm>
#include <type_traits>

namespace gametools::destruction {
namespace {

bool valid(TargetKey key) {
    return key.kind == TargetKind::Part || key.kind == TargetKind::Joint || key.kind == TargetKind::Cell;
}

template<class Event>
DamagePlan resolve(std::span<const Durability> targets, std::span<const Event> events) {
    constexpr bool repair = std::is_same_v<Event, Repair>;
    struct Entry {
        Durability target;
        std::uint32_t value;
    };
    std::vector<Entry> entries;
    entries.reserve(targets.size());
    for (const auto& t : targets) {
        if (!valid(t.key) || !t.maximum || t.current > t.maximum) return {DamageStatus::InvalidInput};
        entries.push_back({t, t.current});
    }
    const auto key = [](const Entry& e) { return e.target.key; };
    std::ranges::sort(entries, {}, key);
    if (std::ranges::adjacent_find(entries, {}, key) != entries.end()) return {DamageStatus::InvalidInput};

    // 校验针对原始快照，混合错误按固定优先级返回，不受命中顺序影响。
    bool missing = false, destroyed = false, full = false;
    for (const auto& event : events) {
        if (!valid(event.key)) return {DamageStatus::InvalidInput};
        if constexpr (repair) {
            if (!event.amount) return {DamageStatus::InvalidInput};
        }
        auto it = std::ranges::lower_bound(entries, event.key, {}, key);
        if (it == entries.end() || key(*it) != event.key) {
            missing = true;
            continue;
        }
        if constexpr (repair) {
            destroyed |= it->target.current == 0;
            full |= it->target.current == it->target.maximum;
            it->value += std::min(event.amount, it->target.maximum - it->value);
        } else if (event.damage > event.reduction) {
            it->value -= std::min(it->value, event.damage - event.reduction);
        }
    }
    if (missing) return {DamageStatus::MissingTarget};
    if (destroyed) return {DamageStatus::Destroyed};
    if (full) return {DamageStatus::AlreadyFull};

    DamagePlan result{DamageStatus::Success};
    for (const auto& [t, value] : entries) {
        if (value != t.current) result.changes.push_back({t.key, t.current, value});
    }
    return result;
}
} // namespace

DamagePlan plan_damage(std::span<const Durability> targets, std::span<const Hit> hits) {
    return resolve(targets, hits);
}

DamagePlan plan_repair(std::span<const Durability> targets, std::span<const Repair> repairs) {
    return resolve(targets, repairs);
}

} // namespace gametools::destruction
