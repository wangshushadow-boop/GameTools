#include <gametools/crafting/recipe.hpp>
#include <SafeInt.hpp>
#include <algorithm>
#include <functional>

namespace gametools::crafting {
namespace {

bool valid(std::span<const Ingredient> items, std::size_t size) noexcept {
    if (items.empty()) return false;
    for (const auto& item : items) {
        if (item.index >= size || item.units <= 0) return false;
    }
    return true;
}

bool fits(std::span<const Ingredient> items, std::int32_t batches, std::size_t size) noexcept {
    // 所有数量均为正。总量在范围内时，同侧每一项也一定在范围内。
    const auto limit = INT32_MAX / batches;
    std::int32_t total = 0;
    for (const auto& item : items) {
        if (item.units > limit) return false;
        if (!SafeAdd(total, item.units, total) || total > limit) {
            // 合计超限时逐类检查，避免把多种各自合法的物品误判为溢出。
            for (std::size_t i = 0; i < size; ++i) {
                std::int32_t units = 0;
                for (const auto& row : items) {
                    if (row.index == i && (!SafeAdd(units, row.units, units) || units > limit)) return false;
                }
            }
            return true;
        }
    }
    return true;
}

} // namespace

BatchQuote quote_batches(std::span<const std::int32_t> units, std::span<const std::int32_t> available,
                         std::int32_t batches, std::int32_t output_per_batch,
                         std::int32_t output_room, std::span<std::int32_t> costs) noexcept {
    constexpr BatchQuote invalid{RecipeStatus::InvalidInput, 0};
    const auto size = units.size();
    if (!size || size != available.size() || batches <= 0 || output_per_batch <= 0 || output_room < 0)
        return invalid;
    if (costs.size() < size) return {RecipeStatus::BufferTooSmall, 0};
    const auto overlaps = [&](const auto input) {
        std::less<const std::int32_t*> less;
        return less(costs.data(), input.data() + size) && less(input.data(), costs.data() + size);
    };
    if (overlaps(units) || overlaps(available)) return invalid;

    const auto room = output_room / output_per_batch;
    const auto limit = INT32_MAX / batches;
    if (output_per_batch > limit) return {RecipeStatus::Overflow, 0};
    auto maximum = room;
    bool consumes = false;
    for (std::size_t i = 0; i < size; ++i) {
        if (units[i] < 0 || available[i] < 0) return invalid;
        if (units[i] > limit) return {RecipeStatus::Overflow, 0};
        if (!units[i]) continue;
        consumes = true;
        maximum = std::min(maximum, available[i] / units[i]);
    }
    if (!consumes) return invalid;
    for (std::size_t i = 0; i < size; ++i) costs[i] = units[i] * batches;
    if (batches > room) return {RecipeStatus::NoCapacity, maximum};
    return {batches > maximum ? RecipeStatus::InsufficientMaterials : RecipeStatus::Success, maximum};
}

RecipeResult plan_recipe(std::span<const Ingredient> inputs, std::span<const Ingredient> outputs,
                         std::int32_t batches, std::span<const std::int32_t> available,
                         std::span<RecipeLine> lines) noexcept {
    const auto size = available.size();
    if (lines.size() < size) return {RecipeStatus::BufferTooSmall, size};
    if (batches <= 0 || !valid(inputs, size) || !valid(outputs, size) ||
        std::any_of(available.begin(), available.end(), [](auto count) { return count < 0; })) {
        return {RecipeStatus::InvalidInput, size};
    }
    if (!fits(inputs, batches, size) || !fits(outputs, batches, size)) return {RecipeStatus::Overflow, size};

    std::fill_n(lines.begin(), size, RecipeLine{});
    for (const auto& item : inputs) lines[item.index].consume += item.units;
    for (const auto& item : outputs) lines[item.index].produce += item.units;
    auto status = RecipeStatus::Success;
    for (std::size_t i = 0; i < size; ++i) {
        auto& line = lines[i];
        line.consume *= batches;
        line.produce *= batches;
        line.missing = std::max(line.consume - available[i], 0);
        if (line.missing) status = RecipeStatus::InsufficientMaterials;
    }
    return {status, size};
}

} // namespace gametools::crafting
