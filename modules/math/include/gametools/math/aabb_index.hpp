#pragma once
#include <gametools/math/geometry.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace gametools::math {

// 静态索引持有原顺序的盒。跳过非有限或倒置的盒，保留其余下标。超过 INT32_MAX 个盒时索引为空。
class AabbIndex {
public:
    explicit AabbIndex(std::vector<Aabb> boxes);
    // 保留原下标，包含未参与查询的无效盒。
    [[nodiscard]] std::size_t size() const noexcept { return boxes_.size(); }
    [[nodiscard]] const Aabb& operator[](std::size_t i) const noexcept { return boxes_[i]; }
    [[nodiscard]] std::optional<Aabb> region() const noexcept;
    [[nodiscard]] std::size_t reserved_bytes() const noexcept;

    // 覆盖写入升序原下标，只返回小于 before 的项。不同查询可各自复用输出缓冲。
    void find(const Aabb& query, std::vector<std::int32_t>& hits, std::int32_t before = INT32_MAX) const;

private:
    struct Node {
        Aabb bounds;
        std::int32_t begin, end;
        std::size_t next;
    };
    void build(std::int32_t begin, std::int32_t end);
    std::vector<Aabb> boxes_;
    std::vector<std::int32_t> order_;
    std::vector<Node> nodes_;
};

} // namespace gametools::math
