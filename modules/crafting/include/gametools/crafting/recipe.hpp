#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace gametools::crafting {

enum class RecipeStatus { Success, InvalidInput, BufferTooSmall, Overflow, InsufficientMaterials, NoCapacity };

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

struct BatchQuote {
    RecipeStatus status;
    std::int32_t maximum;
};

// 原料按索引汇总，成品单独存放。缺料或仓满时仍报价，只有 Success 可用于扣料。
// costs 的前 units.size() 项写入整批用量，不得覆盖输入。无效、越界或溢出不写入。
[[nodiscard]] BatchQuote quote_batches(std::span<const std::int32_t> units,
                                       std::span<const std::int32_t> available,
                                       std::int32_t batches, std::int32_t output_per_batch,
                                       std::int32_t output_room, std::span<std::int32_t> costs) noexcept;

// 每批的投入和产出分别汇总。lines 与输入不重叠，前 available.size() 行按库存索引对应。
// 仅成功与缺料时写出完整明细，缺料时不能提交。容量和工单状态由调用方维护。
[[nodiscard]] RecipeResult plan_recipe(std::span<const Ingredient> inputs,
                                       std::span<const Ingredient> outputs,
                                       std::int32_t batches,
                                       std::span<const std::int32_t> available,
                                       std::span<RecipeLine> lines) noexcept;

} // namespace gametools::crafting
