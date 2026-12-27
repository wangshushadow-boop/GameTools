#pragma once
#include <cstdint>

namespace gametools::combat {

enum class MagazineAction { Blocked, Fire, Reload };

// 以已用弹数保存进度。临时缩容只影响余量，直到完成装填才按当前容量结算。
struct Magazine {
    std::int32_t capacity;
    std::int32_t spent;
    std::int32_t reserve;

    [[nodiscard]] std::int32_t rounds() const noexcept;
    [[nodiscard]] bool can_reload() const noexcept;
    [[nodiscard]] bool auto_reload() const noexcept;

    // 在快照上尝试一次操作。空匣扣扳机转为装填，开始装填不消耗备弹。
    [[nodiscard]] MagazineAction use(bool reload) noexcept;
    // 调用方确认装填未取消后，使用最新快照结算，返回本次实际消耗的备弹数。
    [[nodiscard]] std::int32_t finish_reload() noexcept;

    bool operator==(const Magazine&) const = default;
};

} // namespace gametools::combat
