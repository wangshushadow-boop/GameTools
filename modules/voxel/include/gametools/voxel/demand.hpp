#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace gametools::voxel {

enum class ChunkTier : std::uint8_t { Required, Core, Active, Preload, Cache };

// 几何查询产生观察需求，调用方也可提供强制加载或前方预取需求。
struct ChunkPriority {
    double distance_squared; // 非负有限值，与半径使用同一长度单位。
    ChunkTier tier;
    bool ahead;

    // 默认值是合并的单位元，便于按键累积。
    constexpr ChunkPriority() noexcept
        : ChunkPriority(ChunkTier::Cache, std::numeric_limits<double>::max(), false) {}
    constexpr ChunkPriority(ChunkTier level, double squared, bool predicted) noexcept
        : distance_squared(squared), tier(level), ahead(predicted) {}

    // 只合并同一块。不同观察者可分别贡献最高优先级、最短距离和前向标记。
    void merge(ChunkPriority other) noexcept {
        if (!other.valid()) return;
        tier = std::min(tier, other.tier);
        distance_squared = std::min(distance_squared, other.distance_squared);
        ahead |= other.ahead;
    }

    // 已有块保留到缓存圈，不占暂存窗口。新块按优先级使用剩余额度，省略时不限数量。
    [[nodiscard]] bool retain(bool resident, std::size_t remaining = std::numeric_limits<std::size_t>::max()) const noexcept {
        return valid() && (resident || (remaining && tier <= ChunkTier::Preload));
    }

    [[nodiscard]] bool requires_installation() const noexcept {
        return valid() && tier <= ChunkTier::Active;
    }

    bool operator==(const ChunkPriority&) const noexcept = default;
    bool operator<(const ChunkPriority& other) const noexcept {
        if (tier != other.tier) return tier < other.tier;
        if (ahead != other.ahead) return ahead;
        return distance_squared < other.distance_squared;
    }

private:
    [[nodiscard]] bool valid() const noexcept {
        return tier <= ChunkTier::Cache && distance_squared >= 0 && std::isfinite(distance_squared);
    }
};

// 每组半径只校验、平方一次。命中分界归内圈，缓存圈外没有需求。
class ChunkBands {
public:
    [[nodiscard]] static std::optional<ChunkBands> make(
        double core, double active, double preload, double cache) noexcept;

    [[nodiscard]] std::optional<ChunkPriority> observe(double distance_squared) const noexcept {
        if (!(distance_squared >= 0 && distance_squared <= cache_squared)) return std::nullopt;
        const auto tier = distance_squared <= core_squared ? ChunkTier::Core :
                          distance_squared <= active_squared ? ChunkTier::Active :
                          distance_squared <= preload_squared ? ChunkTier::Preload : ChunkTier::Cache;
        return ChunkPriority{tier, distance_squared, false};
    }

private:
    ChunkBands() = default;
    double core_squared, active_squared, preload_squared, cache_squared;
};

} // namespace gametools::voxel
