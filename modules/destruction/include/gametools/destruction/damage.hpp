#pragma once
#include <compare>
#include <cstdint>
#include <span>
#include <vector>

namespace gametools::destruction {

// 格子由调用方在本次结算中映射为唯一编号。
enum class TargetKind { Part, Joint, Cell };

struct TargetKey {
    TargetKind kind;
    std::uint64_t id;
    auto operator<=>(const TargetKey&) const = default;
};

struct Durability {
    TargetKey key;
    std::uint32_t current;
    std::uint32_t maximum;
    bool operator==(const Durability&) const = default;
};

struct Hit {
    TargetKey key;
    std::uint32_t damage;
    std::uint32_t reduction;
    bool operator==(const Hit&) const = default;
};

struct Repair {
    TargetKey key;
    std::uint32_t amount;
};

struct DurabilityChange {
    TargetKey key;
    std::uint32_t before;
    std::uint32_t after;
    // 仅变化项进入结果，after 为零就表示本次损毁。
    bool operator==(const DurabilityChange&) const = default;
};

enum class DamageStatus { Success, InvalidInput, MissingTarget, Destroyed, AlreadyFull };

struct DamagePlan {
    DamageStatus status;
    std::vector<DurabilityChange> changes{};
    bool operator==(const DamagePlan&) const = default;
};

// 单次命中先扣除防护，实际伤害和剩余耐久均以零为下限。
[[nodiscard]] constexpr std::uint32_t remaining_durability(
    std::uint32_t current, std::uint32_t damage, std::uint32_t reduction) noexcept {
    if (damage <= reduction) return current;
    const auto loss = damage - reduction;
    return loss >= current ? 0 : current - loss;
}

// 每次命中分别扣除防护。同一目标的多次命中都有效，调用方负责操作去重。
[[nodiscard]] DamagePlan plan_damage(std::span<const Durability> targets, std::span<const Hit> hits);

// 维修独立结算，批次开始时已满或已毁的对象会令整批拒绝。
[[nodiscard]] DamagePlan plan_repair(std::span<const Durability> targets, std::span<const Repair> repairs);

} // namespace gametools::destruction
