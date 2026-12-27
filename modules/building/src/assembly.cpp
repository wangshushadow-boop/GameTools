#include <gametools/building/assembly.hpp>
#include <map>
#include <utility>

namespace gametools::building {
namespace {
using Id = AssemblyId;
using Status = AssemblyStatus;
using Groups = std::vector<AssemblyGroup>;

// 父编号严格递减即可排除任意长度的环。只为实际成员计路径，不展开每组的祖先表。
bool valid(Id parts, const auto& groups, AssemblyLimits limits, std::vector<Id>* output = nullptr) {
    if (parts < 0 || parts > limits.max_parts || parts > limits.max_path_entries ||
        limits.max_groups < 0 || groups.size() > std::size_t(limits.max_groups)) return false;
    if (groups.empty() && !output) return true;
    std::vector<Id> scratch;
    auto& owners = output ? *output : scratch;
    owners.assign(parts, 0);
    if (groups.empty()) return true;
    std::vector<bool> used(groups.size()+1);
    std::vector<Id> depth(groups.size()+1);
    auto remaining = limits.max_path_entries - parts;
    for (std::size_t i = 0; i < groups.size(); ++i) {
        const auto& group = groups[i];
        if (group.parent < 0 || std::size_t(group.parent) > i) return false;
        const auto level = depth[i+1] = depth[group.parent]+1;
        used[group.parent] = true;
        if (group.members.size() > std::size_t(remaining / level)) return false;
        remaining -= level * Id(group.members.size());
        for (const Id part : group.members) {
            if (part < 1 || part > parts || owners[part-1]) return false;
            owners[part-1] = Id(i+1);
            used[i+1] = true;
        }
    }
    return std::find(used.begin(), used.end(), false) == used.end();
}

bool has_group(const AssemblyView& design, Id group) {
    return group >= 0 && std::size_t(group) <= design.groups.size();
}

std::vector<bool> subtree(const AssemblyView& design, Id root) {
    if (!root) return std::vector<bool>(design.parts, true);
    std::vector<bool> inside(design.groups.size()+1), selected(design.parts);
    inside[root] = true;
    for (std::size_t i = 0; i < design.groups.size(); ++i) {
        const auto& group = design.groups[i];
        if (!inside[i+1] && !inside[group.parent]) continue;
        inside[i+1] = true;
        for (Id part : group.members) selected[part-1] = true;
    }
    return selected;
}

AssemblyGroup copy_group(const AssemblyGroupView& group) {
    return {group.parent, {group.members.begin(), group.members.end()}};
}

// 逆序标记保留分支，正序压紧组号。替换时保留目标空壳，供新子设计挂接。
Groups project(const AssemblyView& design, AssemblyIds remap, Id root, Id target = 0) {
    std::vector<Id> index(design.groups.size()+1);
    if (target) index[target] = 1;
    for (std::size_t id = design.groups.size(); id > std::size_t(root); --id) {
        const auto& group = design.groups[id-1];
        if (index[id] || std::ranges::any_of(group.members, [&](Id part){ return remap[part-1] != 0; }))
            index[id] = index[group.parent] = 1;
    }
    index[root] = 0;
    Groups result;
    for (std::size_t i = root; i < design.groups.size(); ++i) {
        if (!index[i+1]) continue;
        const auto& group = design.groups[i];
        result.push_back({index[group.parent], {}});
        index[i+1] = Id(result.size());
        for (Id part : group.members)
            if (Id next = remap[part-1]) result.back().members.push_back(next);
    }
    return result;
}
} // namespace

bool valid_assembly(const AssemblyView& design, AssemblyLimits limits) {
    return valid(design.parts, design.groups, limits);
}

std::optional<AssemblyIndex> index_assembly(const AssemblyView& design, AssemblyLimits limits) {
    AssemblyIndex index;
    if (!valid(design.parts, design.groups, limits, &index.owners)) return std::nullopt;
    index.parents.reserve(design.groups.size());
    for (const auto& group : design.groups) index.parents.push_back(group.parent);
    return index;
}

Id direct_group(const AssemblyView& design, Id part) noexcept {
    if (part < 1 || part > design.parts) return 0;
    for (std::size_t i = 0; i < design.groups.size(); ++i) {
        const auto members = design.groups[i].members;
        if (std::ranges::find(members, part) != members.end()) return Id(i+1);
    }
    return 0;
}

std::vector<Id> assembly_members(const AssemblyView& design, Id group, AssemblyLimits limits) {
    if (!has_group(design, group) || !valid_assembly(design, limits)) return {};
    const auto selected = subtree(design, group);
    std::vector<Id> result;
    for (Id i = 0; i < design.parts; ++i)
        if (selected[i]) result.push_back(i+1);
    return result;
}

bool valid_assembly_path(AssemblyIds path, AssemblyLimits limits) noexcept {
    if (limits.max_groups < 0 || limits.max_path_entries < 0 || path.size() > std::size_t(limits.max_path_entries))
        return false;
    Id previous = 0;
    for (std::size_t i = 1; i < path.size(); ++i) {
        if (path[i] <= previous || path[i] > limits.max_groups) return false;
        previous = path[i];
    }
    return true;
}

AssemblyPlan capture_assembly(std::span<const AssemblyIds> paths, AssemblyLimits limits) {
    if (paths.empty()) return {Status::InvalidInput};
    if (limits.max_parts < 0 || paths.size() > std::size_t(limits.max_parts)) return {Status::PartLimit};
    bool single = !paths.front().empty();
    auto remaining = limits.max_path_entries;
    for (const auto path : paths) {
        if (!valid_assembly_path(path, limits)) return {Status::InvalidInput};
        if (path.size() > std::size_t(remaining)) return {Status::Limit};
        remaining -= Id(path.size());
        single = single && !path.empty() && path.front() == paths.front().front();
    }
    // 同一实例重存不增加层级。跨实例时将首项也作为分组键，按首次出现的顺序编号。
    std::map<std::pair<Id,Id>, Id> nodes;
    Groups groups;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        Id parent = 0;
        for (Id key : paths[i].subspan(single ? 1 : 0)) {
            auto [it, inserted] = nodes.try_emplace({parent,key}, 0);
            if (inserted) {
                if (Id(groups.size()) >= limits.max_groups) return {Status::Limit};
                groups.push_back({parent, {}});
                it->second = Id(groups.size());
            }
            parent = it->second;
        }
        if (parent) groups[parent-1].members.push_back(Id(i+1));
    }
    // 多个实例合并后，每件还要容纳新根。原分组数超限优先于展开路径超限。
    if (!single && paths.size() > std::size_t(remaining)) return {Status::PathLimit};
    return {Status::Success, std::move(groups)};
}

AssemblyPlan group_parts(const AssemblyView& design, AssemblyIds parts, AssemblyLimits limits) {
    std::vector<Id> owners;
    if (parts.empty() || !valid(design.parts, design.groups, limits, &owners) || parts.size() > std::size_t(design.parts))
        return {Status::InvalidInput};
    std::vector<bool> chosen(design.parts);
    for (Id part : parts) {
        if (part < 1 || part > design.parts || chosen[part-1]) return {Status::InvalidInput};
        chosen[part-1] = true;
    }
    // 逆序累加命中数，首次包含全部选中件的组是最低公共父组。
    struct Count { Id total = 0, selected = 0; };
    std::vector<Count> counts(design.groups.size()+1);
    Id parent = 0;
    for (Id id = Id(design.groups.size()); id > 0; --id) {
        const auto& group = design.groups[id-1];
        auto& count = counts[id];
        count.total += Id(group.members.size());
        for (Id part : group.members) {
            if (chosen[part-1]) ++count.selected;
        }
        if (!parent && count.selected == Id(parts.size())) parent = id;
        counts[group.parent].total += count.total;
        counts[group.parent].selected += count.selected;
    }
    const auto adopt = [&](std::size_t i) {
        return design.groups[i].parent == parent && counts[i+1].selected;
    };
    std::size_t insert = design.groups.size();
    for (std::size_t i = parent; i < design.groups.size(); ++i) {
        if (!adopt(i)) continue;
        if (counts[i+1].selected != counts[i+1].total) return {Status::Conflict};
        insert = parent;
    }
    if (Id(design.groups.size()) >= limits.max_groups) return {Status::Limit};
    const Id added = Id(insert+1);
    Groups groups;
    groups.reserve(design.groups.size()+1);
    for (std::size_t i = 0; i <= design.groups.size(); ++i) {
        if (i == insert) {
            groups.push_back({parent, {}});
            for (Id part : parts)
                if (owners[part-1] == parent) groups.back().members.push_back(part);
        }
        if (i == design.groups.size()) break;
        auto group = copy_group(design.groups[i]);
        if (Id(i+1) == parent) std::erase_if(group.members, [&](Id part){ return chosen[part-1]; });
        if (adopt(i)) group.parent = added;
        else if (group.parent >= added) ++group.parent;
        groups.push_back(std::move(group));
    }
    if (!valid(design.parts, groups, limits)) return {Status::Limit};
    return {Status::Success, std::move(groups), added};
}

AssemblyPlan ungroup(const AssemblyView& design, Id group, AssemblyLimits limits) {
    if (!group || !has_group(design, group) || !valid_assembly(design, limits)) return {Status::InvalidInput};
    const auto& removed = design.groups[group-1];
    Groups groups;
    groups.reserve(design.groups.size()-1);
    for (std::size_t i = 0; i < design.groups.size(); ++i) {
        if (Id(i+1) == group) continue;
        auto item = copy_group(design.groups[i]);
        if (Id(i+1) == removed.parent)
            item.members.insert(item.members.end(), removed.members.begin(), removed.members.end());
        if (item.parent == group) item.parent = removed.parent;
        else if (item.parent > group) --item.parent;
        groups.push_back(std::move(item));
    }
    return {Status::Success, std::move(groups)};
}

AssemblyPlan project_assembly(const AssemblyView& design, AssemblyIds parts, Id root, AssemblyLimits limits) {
    if (parts.empty() || !has_group(design, root) || !valid_assembly(design, limits)) return {Status::InvalidInput};
    const auto selected = subtree(design, root);
    std::vector<Id> remap(design.parts);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const Id id = parts[i];
        if (id < 1 || id > design.parts || !selected[id-1] || remap[id-1]) return {Status::InvalidInput};
        remap[id-1] = Id(i+1);
    }
    return {Status::Success, project(design, remap, root)};
}

CompositionPlan compose_assembly(const AssemblyView& design, const AssemblyView& child,
                                 Id target, AssemblyLimits limits) {
    if (!has_group(design, target) || !valid_assembly(design, limits) || child.parts <= 0 ||
        !valid_assembly(child, limits)) return {{Status::InvalidInput}};
    if (design.parts > INT32_MAX - child.parts) return {{Status::PartLimit}};
    const auto removed = target ? subtree(design, target) : std::vector<bool>(design.parts);
    const auto count = design.parts - std::count(removed.begin(), removed.end(), true) + child.parts;
    if (count > limits.max_parts) return {{Status::PartLimit}};

    CompositionPlan result{{Status::Success}};
    result.sources.reserve(count);
    std::vector<Id> remap(design.parts);
    Id start = 0;
    const auto append = [&] {
        start = Id(result.sources.size());
        for (Id i = 0; i < child.parts; ++i) result.sources.push_back(design.parts+i+1);
    };
    for (Id i = 0; i < design.parts; ++i) {
        if (!removed[i]) {
            result.sources.push_back(i+1);
            remap[i] = Id(result.sources.size());
        } else if (!result.replaced_first) {
            result.replaced_first = i+1;
            append();
        }
    }
    if (!target) append();

    // 先裁掉旧子树，保留目标组及其祖先，再依子设计原顺序挂接。
    auto& groups = result.hierarchy.groups;
    groups = project(design, remap, 0, target);
    if (groups.size() + child.groups.size() + !target > std::size_t(limits.max_groups)) return {{Status::Limit}};
    if (!target) {
        groups.push_back({0, {}});
        target = Id(groups.size());
    }
    result.hierarchy.group = target;
    const Id base = Id(groups.size());
    std::vector<bool> assigned(child.parts);
    for (const auto& group : child.groups) {
        groups.push_back({group.parent ? base+group.parent : target, {}});
        for (Id part : group.members) {
            assigned[part-1] = true;
            groups.back().members.push_back(start+part);
        }
    }
    for (Id i = 0; i < child.parts; ++i)
        if (!assigned[i]) groups[target-1].members.push_back(start+i+1);
    if (!valid(Id(count), groups, limits)) return {{Status::Limit}};
    return result;
}
} // namespace gametools::building
