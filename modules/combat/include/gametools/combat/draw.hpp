#pragma once
#include <cstdint>

namespace gametools::combat {

// 最短蓄力阶段只提供基础威力，超过阈值后才线性增加额外威力。
struct Draw {
    double duration;
    double minimum_fraction;

    [[nodiscard]] float strength(double elapsed) const noexcept;
    [[nodiscard]] double release_at(double started) const noexcept;
    [[nodiscard]] std::int32_t power(float strength, std::int32_t base, std::int32_t bonus) const noexcept;

private:
    bool valid() const noexcept;
};

} // namespace gametools::combat
