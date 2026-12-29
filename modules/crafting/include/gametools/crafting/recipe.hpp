#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::crafting {

enum class RecipeStatus { Success, InvalidInput, BufferTooSmall, Overflow, InsufficientMaterials };

struct Ingredient {
    std::uint32_t index;
    std::int32_t units;
};

struct RecipeLine {
    std::int32_t consume;
    std::int32_t produce;
    std::int32_t missing;

    bool operator==(const RecipeLine&) const = default;
};

struct RecipeResult {
    RecipeStatus status;
    std::size_t required_size;
};

// 原料按物品索引汇总，成品存入单独仓位。无效输入或无法开工均返回 0。
[[nodiscard]] std::int32_t max_batches(std::span<const std::int32_t> units,
                                       std::span<const std::int32_t> available,
                                       std::int32_t output_per_batch,
                                       std::int32_t output_room) noexcept;

// 每批的投入和产出分别汇总。lines 与输入不重叠，前 available.size() 行按库存索引对应。
// 仅成功与缺料时写出完整明细，缺料时不能提交。容量和工单状态由调用方维护。
[[nodiscard]] RecipeResult plan_recipe(std::span<const Ingredient> inputs,
                                       std::span<const Ingredient> outputs,
                                       std::int32_t batches,
                                       std::span<const std::int32_t> available,
                                       std::span<RecipeLine> lines) noexcept;

} // namespace gametools::crafting
