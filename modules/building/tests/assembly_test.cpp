#include <gametools/building/assembly.hpp>
#include <cstdio>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "assembly_test.cpp:%d\n", line); ++failures; }
    };
    using Ids = std::vector<AssemblyId>;
    using Groups = std::vector<AssemblyGroup>;
    using enum AssemblyStatus;
    constexpr AssemblyLimits limits{10, 10, 30};
    const Ids left{1, 3}, right{2, 4}, all{1, 2, 3, 4};
    const AssemblyView design{4, {{0, {}}, {1, left}, {1, right}}};
    check(valid_assembly(design, limits) && direct_group(design, 3) == 2, __LINE__);
    check(!valid_assembly({4, {{0, left}, {1, left}}}, limits), __LINE__);
    check(!valid_assembly({4, {{1, left}}}, limits), __LINE__);
    check(!valid_assembly({4, {{0, {}}}}, limits), __LINE__);
    check(assembly_members(design, 1, limits) == all, __LINE__);
    check(group_parts(design, Ids{1, 2, 4}, limits).status == Conflict, __LINE__);
    check(group_parts(design, Ids{1, 1}, limits).status == InvalidInput, __LINE__);
    const auto grouped = group_parts(design, all, limits);
    check(grouped.status == Success && grouped.group == 2 &&
          grouped.groups == Groups{{0, {}}, {1, {}}, {2, left}, {2, right}}, __LINE__);
    const auto nested = group_parts(design, Ids{3, 1}, limits);
    check(nested.group == 4 && nested.groups.back() == AssemblyGroup{2, {3, 1}}, __LINE__);
    check(ungroup(design, 2, limits).groups == Groups{{0, left}, {1, right}}, __LINE__);
    check(project_assembly(design, Ids{4, 2}, 1, limits).groups == Groups{{0, {2, 1}}}, __LINE__);
    check(project_assembly(design, right, 2, limits).status == InvalidInput, __LINE__);

    // 被替换的成员不连续。目标组沿用编号，子设计中的独立件归入目标组。
    const Ids one{1};
    const AssemblyView child{2, {{0, one}}};
    const auto replaced = compose_assembly(design, child, 2, limits);
    check(replaced.replaced_first == 1 && replaced.sources == Ids{5, 6, 2, 4} &&
          replaced.hierarchy.groups == Groups{{0, {}}, {1, {2}}, {1, {3, 4}}, {2, {1}}}, __LINE__);
    check(compose_assembly(design, child, 0, limits).hierarchy.group == 4, __LINE__);
    check(compose_assembly(design, child, 0, {5, 10, 30}).hierarchy.status == PartLimit, __LINE__);
    check(assembly_members(design, 2, limits) == left, __LINE__);

    const Ids a{42}, b{52};
    const AssemblyIds paths[]{a, b};
    check(capture_assembly(paths, {2, 2, 3}).status == PathLimit, __LINE__);
    check(capture_assembly(paths, {2, 2, 4}).groups == Groups{{0, {1}}, {0, {2}}}, __LINE__);
    const auto index = index_assembly(design, limits);
    if (!index) return 1;
    std::vector<Ids> built(4);
    index->expand(-4, [&](AssemblyId id, AssemblyIds path) { built[id-1].assign(path.begin(), path.end()); });
    check(built[2] == Ids{-4, 1, 2} && built[3] == Ids{-4, 1, 3}, __LINE__);
    const AssemblyIds same[]{built[0], built[1], built[2], built[3]};
    check(capture_assembly(same, limits).groups == Groups{{0, {}}, {1, left}, {1, right}}, __LINE__);

    constexpr int depth = 65536;
    AssemblyView deep{1, {}};
    for (int i = 0; i < depth; ++i) deep.groups.push_back({i, {}});
    deep.groups.back().members = one;
    check(!valid_assembly(deep, {1, depth, depth}), __LINE__);
    const auto chain = index_assembly(deep, {1, depth, depth+1});
    if (!chain) return 1;
    chain->expand(7, [&](AssemblyId, AssemblyIds path) {
        check(path.size() == depth+1 && path.front() == 7 && path.back() == depth, __LINE__);
    });
    return failures != 0;
}
