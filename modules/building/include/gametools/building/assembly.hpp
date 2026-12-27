#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gametools::building {

// 零件和组均从 1 连续编号，0 是隐式根。父组先于子组，成员只记录直属零件。
using AssemblyId = std::int32_t;
using AssemblyIds = std::span<const AssemblyId>;

struct AssemblyGroupView {
    AssemblyId parent;
    AssemblyIds members;
};

struct AssemblyView {
    std::int32_t parts;
    std::vector<AssemblyGroupView> groups; // 借用各组的成员数组。
};

struct AssemblyLimits {
    std::int32_t max_parts;
    std::int32_t max_groups;
    std::int32_t max_path_entries; // 每件计一个根编号和全部祖先组编号。
};

struct AssemblyGroup {
    AssemblyId parent;
    std::vector<AssemblyId> members;
    bool operator==(const AssemblyGroup&) const = default;
};

enum class AssemblyStatus { Success, InvalidInput, Conflict, PartLimit, PathLimit, Limit };

struct AssemblyPlan {
    AssemblyStatus status;
    std::vector<AssemblyGroup> groups{};
    AssemblyId group = 0; // 新分组或嵌入的目标组。
};

[[nodiscard]] bool valid_assembly(const AssemblyView& design, AssemblyLimits limits);
[[nodiscard]] AssemblyId direct_group(const AssemblyView& design, AssemblyId part) noexcept;
// 按零件编号升序返回整棵子树，根组包含所有零件。非法输入返回空表。
[[nodiscard]] std::vector<AssemblyId> assembly_members(const AssemblyView& design, AssemblyId group,
                                                       AssemblyLimits limits);

// 路径首项是调用方给出的实例标记，其后是严格递增的组号。空路径表示独立零件。
[[nodiscard]] bool valid_assembly_path(AssemblyIds path, AssemblyLimits limits) noexcept;
[[nodiscard]] AssemblyPlan capture_assembly(std::span<const AssemblyIds> paths, AssemblyLimits limits);

// 校验时记录直属关系。确定实例编号后再按零件顺序展开，不保留输入视图。
class AssemblyIndex {
public:
    // 便于调用方将常驻的成员与父组映射计入设计缓存预算。
    [[nodiscard]] std::size_t reserved_bytes() const noexcept {
        return (owners.capacity() + parents.capacity()) * sizeof(AssemblyId);
    }

    // 复用一条路径缓冲。传给 write 的视图只在回调期间有效。
    template<class Write>
    void expand(AssemblyId instance, Write write) const {
        std::vector<AssemblyId> path;
        for (std::size_t i = 0; i < owners.size(); ++i) {
            path.clear();
            for (auto id = owners[i]; id; id = parents[id-1]) path.push_back(id);
            path.push_back(instance);
            std::reverse(path.begin(), path.end());
            write(AssemblyId(i+1), AssemblyIds(path));
        }
    }
private:
    std::vector<AssemblyId> owners, parents;
    friend std::optional<AssemblyIndex> index_assembly(const AssemblyView&, AssemblyLimits);
};

[[nodiscard]] std::optional<AssemblyIndex> index_assembly(const AssemblyView& design, AssemblyLimits limits);

[[nodiscard]] AssemblyPlan group_parts(const AssemblyView& design, AssemblyIds parts, AssemblyLimits limits);
[[nodiscard]] AssemblyPlan ungroup(const AssemblyView& design, AssemblyId group, AssemblyLimits limits);

// 按传入顺序给保留件重新编号。指定子树时将该组提升为隐式根。
[[nodiscard]] AssemblyPlan project_assembly(const AssemblyView& design, AssemblyIds parts,
                                            AssemblyId root, AssemblyLimits limits);

struct CompositionPlan {
    AssemblyPlan hierarchy;
    // 新设计每个零件的来源。原件沿用旧编号，子设计编号加上原设计件数。
    std::vector<AssemblyId> sources{};
    AssemblyId replaced_first = 0;
};

// target 为 0 时追加新组，否则在目标组的首件处替换整棵子树。
[[nodiscard]] CompositionPlan compose_assembly(const AssemblyView& design, const AssemblyView& child,
                                              AssemblyId target, AssemblyLimits limits);

} // namespace gametools::building
