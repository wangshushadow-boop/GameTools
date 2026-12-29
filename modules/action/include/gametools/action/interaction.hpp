#pragma once
#include <optional>

namespace gametools::action {

struct InteractionRank {
    bool available;
    double distance_squared;
};

// 在调用方筛选过的目标中，优先可执行的操作，其次选最近的。等距保留先到者。
[[nodiscard]] bool prefer_interaction(InteractionRank candidate, std::optional<InteractionRank> current) noexcept;

} // namespace gametools::action
