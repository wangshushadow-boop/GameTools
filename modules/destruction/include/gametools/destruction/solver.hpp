#pragma once
#include <gametools/destruction/collapse.hpp>
#include <memory>

namespace gametools::destruction {

namespace detail { struct Graph; }

struct StructureCheck {
    StabilityResult support;
    LoadResult load{LoadStatus::InvalidInput}; // 支撑失败或存在脱落组时不分载。
    bool operator==(const StructureCheck&) const = default;
};

struct StructureStats {
    bool reused{};             // 最近一次 prepare 是否复用拓扑
    std::size_t passes{};      // 本次求解实际轮数，含收敛确认
    std::size_t folded{};      // 对照中各轮折叠的无锚分支节点数
    std::size_t differences{}; // 支撑或分载明细不一致的轮数
};

// 单个调用方持有一份有向索引与工作区，不能并发使用。输入不被借用，结果独立持有。
// 对照模式每轮额外试算单接口分支，仍返回完整逐件求解的结果。
class StructureSolver {
public:
    explicit StructureSolver(bool compare_branches = false);
    ~StructureSolver();

    // 逐项核对本次完整的节点和物理接头，变化时重建。失败后禁止沿用上一次的图。
    [[nodiscard]] StabilityStatus prepare(std::span<const StabilityNode> nodes,
                                          std::span<const StabilityEdge> edges);
    [[nodiscard]] StructureCheck inspect(std::span<const Anchor> anchors, std::span<const NodeLoad> loads,
                                         std::span<const EdgeCapacity> capacities);
    [[nodiscard]] CollapsePlan collapse(std::span<const Anchor> anchors, std::span<const NodeLoad> loads,
                                        std::span<const EdgeCapacity> capacities, std::span<const NodeId> destroyed,
                                        std::span<const ConnectionId> broken, std::size_t max_rounds);
    [[nodiscard]] StructureStats stats() const noexcept;
    [[nodiscard]] std::size_t reserved_bytes() const noexcept;

private:
    std::unique_ptr<detail::Graph> graph_;
};

} // namespace gametools::destruction
