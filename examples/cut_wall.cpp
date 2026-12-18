#include <gametools/destruction/support.hpp>
#include <gametools/voxel/components.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

namespace {

using namespace gametools::voxel;
using namespace gametools::destruction;

void check(bool ok, const char* step) {
    if (!ok) {
        std::fprintf(stderr, "cut_wall: %s\n", step);
        std::exit(EXIT_FAILURE);
    }
}

// 墙内 0…14 按 X 最快、从下往上编号。15 表示右侧挂件，单独统计，不占墙格。
constexpr int hanger = 15;
constexpr int contact = 9;
using Members = std::set<int>;
using Groups = std::vector<Members>;

struct Outcome {
    Members kept;
    Members removed;
    Groups detached;

    bool operator==(const Outcome&) const = default;
};

struct Wall {
    int center;
    std::array<MaterialId, 15> materials;
    std::array<NodeId, 16> owner; // 0 表示已移出静态结构
    Members feet{0};
    NodeId next_id = 101;

    explicit Wall(int x) : center(x) {
        materials.fill(7);
        owner.fill(100);
        owner[hanger] = 1;
    }

    bool operator==(const Wall&) const = default;
    Coord cell(int i) const { return {center - 2 + i % 5, i / 5, 0}; }
    Region region() const { return {cell(0), {5, 3, 1}}; }
    Members active() const;
    std::vector<NodeId> anchors() const;
    std::vector<Connection> joints() const;
    Groups settle();
    std::optional<Outcome> edit(std::span<const CellEdit> edits, RegionCoverage coverage);
};

Members Wall::active() const {
    Members members;
    for (int i = 0; i < hanger; ++i) {
        check((materials[i] != 0) == (owner[i] != 0), "材料与静态片段归属不符");
        if (materials[i]) members.insert(i);
    }
    if (owner[hanger]) members.insert(hanger);
    return members;
}

std::vector<NodeId> Wall::anchors() const {
    std::vector<NodeId> ids;
    for (int i : feet) ids.push_back(owner[i]);
    return ids;
}

std::vector<Connection> Wall::joints() const {
    if (!owner[contact] || !owner[hanger]) return {};
    return {{'R', owner[contact], owner[hanger]}};
}

Groups Wall::settle() {
    // 一个片段对应一个节点，挂件只能通过接触格上的显式接头获得支撑。
    std::map<NodeId, Members> parts;
    for (int i : active()) parts[owner[i]].insert(i);
    std::vector<NodeId> nodes;
    for (const auto& [id, members] : parts) nodes.push_back(id);
    const auto support = analyze_support(nodes, anchors(), joints());
    check(support.status == SupportStatus::Success, "支撑图引用无效");

    // 将 D1 的每一组还原为实际成员，移交后同步清理静态材料和归属。
    Groups detached;
    for (const auto& group : support.detached_groups) {
        auto& members = detached.emplace_back();
        for (auto id : group) {
            for (int i : parts.at(id)) {
                members.insert(i);
                owner[i] = 0;
                if (i != hanger) materials[i] = 0;
            }
        }
    }
    std::sort(detached.begin(), detached.end());
    return detached;
}

std::optional<Outcome> Wall::edit(std::span<const CellEdit> edits, RegionCoverage coverage) {
    Wall staged = *this;
    const auto bounds = region();
    const auto batch = apply_edits(bounds, staged.materials, edits, 16);
    if (batch.status != EditStatus::Success) return std::nullopt;
    const auto pieces = label_components(bounds, staged.materials, coverage);
    if (pieces.status != ComponentStatus::Success) return std::nullopt;

    // 标签仅在本轮有效。实际改形后为每片分配新 ID，按接触格重建支点和接头。
    if (!batch.changes.empty()) {
        for (int i = 0; i < hanger; ++i) {
            const auto label = pieces.labels[i];
            staged.owner[i] = label ? next_id + label - 1 : 0;
        }
        staged.next_id += pieces.sizes.size();
        std::erase_if(staged.feet, [&](int i) { return !staged.owner[i]; });
    }
    Members removed;
    for (const auto& change : batch.changes) {
        if (change.after == 0) {
            const auto index = change.cell[1] * 5 + change.cell[0] - bounds.origin[0];
            removed.insert(static_cast<int>(index));
        }
    }
    auto detached = staged.settle();
    *this = staged;
    return Outcome{active(), removed, detached};
}

// 独立对照只使用编辑前的格子、接触点和原始请求。墙厚一格，面邻接等价于平面曼哈顿距离为 1。
Outcome reference(const Wall& wall, std::span<const CellEdit> edits) {
    auto remaining = wall.active();
    Outcome result;
    for (const auto& edit : edits) {
        for (int i = 0; i < hanger; ++i) {
            if (edit.cell != wall.cell(i)) continue;
            if (edit.material) remaining.insert(i);
            else if (remaining.erase(i)) result.removed.insert(i);
        }
    }
    const auto adjacent = [](int a, int b) {
        if (a == hanger || b == hanger) return a == contact || b == contact;
        return std::abs(a % 5 - b % 5) + std::abs(a / 5 - b / 5) == 1;
    };
    while (!remaining.empty()) {
        Members group;
        std::vector<int> queue{*remaining.begin()};
        remaining.erase(queue.front());
        bool fixed = false;
        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int i = queue[head];
            group.insert(i);
            if (wall.feet.contains(i)) fixed = true;
            for (int j = 0; j <= hanger; ++j) {
                if (adjacent(i, j) && remaining.erase(j)) queue.push_back(j);
            }
        }
        if (fixed) result.kept.insert(group.begin(), group.end());
        else result.detached.push_back(group);
    }
    return result;
}

// 先按原始请求逐格推导预期，再对照 V2、V3、D1 的实际提交结果。
std::optional<Outcome> compare(Wall& wall, std::span<const CellEdit> edits) {
    const auto expected = reference(wall, edits);
    auto actual = wall.edit(edits, RegionCoverage::Complete);
    if (!actual || *actual != expected) return std::nullopt;
    const auto committed = wall;
    if (!wall.settle().empty() || wall != committed) return std::nullopt;
    return actual;
}

Outcome verify(Wall& wall, std::span<const CellEdit> edits) {
    const auto actual = compare(wall, edits);
    check(actual.has_value(), "提交结果与逐格遍历不符，或移交后重算发生变化");
    return *actual;
}

// 残件移交也会清空静态墙格。按提交前后的材料差异计算最终刷新范围。
std::optional<ChunkUpdates> static_updates(const Wall& before, const Wall& after) {
    std::vector<Coord> changed;
    for (int i = 0; i < hanger; ++i) {
        if (before.materials[i] != after.materials[i]) changed.push_back(before.cell(i));
    }
    return affected_chunks(changed, 16);
}

void run(int x) {
    const CellEdit opening[]{{{x, 0, 0}, 0}, {{x, 1, 0}, 0}};
    const CellEdit repair[]{{{x, 0, 0}, 7}, {{x, 1, 0}, 7}};
    const CellEdit column[]{{{x, 0, 0}, 0}, {{x, 1, 0}, 0}, {{x, 2, 0}, 0}};
    const CellEdit fill[]{{{x, 0, 0}, 7}, {{x, 1, 0}, 7}, {{x, 2, 0}, 7}};
    const Members left{0, 1, 5, 6, 10, 11};
    const Members right{3, 4, 8, 9, 13, 14, hanger};
    const Members middle{2, 7, 12};

    Wall wall(x);
    const auto original = wall;
    const CellEdit conflict[]{{{x, 0, 0}, 0}, {{x, 0, 0}, 7}};
    check(!wall.edit(conflict, RegionCoverage::Complete) && wall == original, "冲突写入不得改动场景");
    check(!wall.edit(column, RegionCoverage::Incomplete) && wall == original, "缺块时丢弃暂存编辑");

    const auto opened = verify(wall, opening);
    check(opened.removed == Members{2, 7} && opened.detached.empty() &&
          wall.owner[0] == wall.owner[contact], "开洞后 13 格仍经顶排连通");
    check(verify(wall, repair).detached.empty() && wall.materials == original.materials, "补洞恢复 15 格");
    const auto repaired = wall;
    check(verify(wall, repair).removed.empty() && wall == repaired, "重复修补保留原片段 ID");

    // 编辑只改变右块，左块的锚点仍要参与完整构件的支撑计算。
    const auto preview = plan_edits(wall.region(), wall.materials, column, 16);
    const auto block = x / 16;
    const ChunkUpdates boundary{{{block, 0, 0}},
                                {{block - 1, 0, 0}, {block, -1, 0}, {block, 0, -1}, {block, 0, 0}}};
    check(preview.status == EditStatus::Success && preview.chunks == boundary && wall == repaired,
          "切列预览应只改变一块、刷新四块且不改动场景");
    const auto cut = verify(wall, column);
    check(cut == Outcome{left, middle, {right}}, "单锚切墙应保留左六格、删除三格、移交右六格和挂件");
    check(static_updates(repaired, wall) == boundary, "右片和中列在同一块，移交后刷新范围不变");
    check(wall.feet == Members{0} && wall.joints().empty(), "右侧接头不得留在静态图");
    const auto patched = verify(wall, fill);
    check(patched.kept.size() == 9 && !wall.owner[hanger] && wall.joints().empty(),
          "补中列只能恢复九格，不能召回右片和挂件");

    Wall both(x);
    both.feet.insert(4);
    const auto split = verify(both, column);
    const auto a = both.owner[0], b = both.owner[4];
    check(split.removed == middle && split.detached.empty() && a != b &&
          both.anchors() == std::vector<NodeId>{a, b} &&
          both.joints() == std::vector<Connection>{{'R', b, 1}}, "双锚保留两片，挂件只连接右片");
    verify(both, fill);
    const auto merged = both.owner[0];
    check(merged != a && merged != b && both.materials == original.materials &&
          std::all_of(both.owner.begin(), both.owner.begin() + hanger, [=](NodeId id) { return id == merged; }) &&
          both.anchors() == std::vector<NodeId>{merged, merged} &&
          both.joints() == std::vector<Connection>{{'R', merged, 1}}, "补列后两个支点和接头都应归属新片段");

    Wall unsupported(x);
    const CellEdit dig[]{{{x - 2, 0, 0}, 0}};
    auto rest = unsupported.active();
    rest.erase(0);
    check(verify(unsupported, dig) == Outcome{{}, {0}, {rest}} && unsupported.feet.empty(),
          "唯一锚点被挖掉后，剩余十四格连同挂件整体脱落");
    const ChunkUpdates whole{{{block - 1, 0, 0}, {block, 0, 0}},
                             {{block - 1, -1, 0}, {block - 1, 0, -1}, {block - 1, 0, 0},
                              {block, -1, 0}, {block, 0, -1}, {block, 0, 0}}};
    check(static_updates(original, unsupported) == whole, "整墙移交后两个内容块和相邻网格都要更新");

    Wall loose(x);
    const CellEdit unhook[]{{{x + 2, 1, 0}, 0}};
    check(verify(loose, unhook).detached == Groups{{hanger}} && loose.joints().empty(),
          "只挖掉接触格时，挂件应单独脱落");
    Wall broken(x);
    const CellEdit cuts[]{{{x, 0, 0}, 0}, {{x, 1, 0}, 0}, {{x, 2, 0}, 0},
                          {{x + 1, 1, 0}, 0}, {{x + 2, 1, 0}, 0}};
    check(verify(broken, cuts).detached == Groups{{3, 4}, {13, 14}, {hanger}},
          "分离的右侧上下两段与挂件应分别移交");
}

// 穷举从整墙一次切除任意子集，验证每个初始成员只归入一个集合。
bool consistent(const Wall& wall, const Outcome& result, const Members& removed, const Members& feet) {
    if (result.removed != removed || wall.feet != feet || wall.active() != result.kept) return false;
    std::array<int, hanger + 1> group{};
    const auto assign = [&](const Members& members, int value) {
        for (int i : members) {
            if (i < 0 || i > hanger || group[i]) return false;
            group[i] = value;
        }
        return true;
    };
    if (!assign(result.kept, 1) || !assign(result.removed, 2)) return false;
    int next_group = 3;
    for (const auto& part : result.detached) {
        if (part.empty() || !assign(part, next_group++)) return false;
    }
    for (int i = 0; i <= hanger; ++i) {
        if (!group[i] || (wall.owner[i] != 0) != (group[i] == 1)) return false;
        if (i < hanger && wall.materials[i] != (group[i] == 1 ? 7u : 0u)) return false;
    }
    // 接触格被挖掉时挂件单独脱落，否则挂件与接触格同组。
    if (removed.contains(contact)) {
        if (group[hanger] < 3 || std::count(group.begin(), group.end(), group[hanger]) != 1) return false;
    } else if (group[hanger] != group[contact]) {
        return false;
    }
    if (group[hanger] != 1) return wall.joints().empty();
    return wall.owner[hanger] == 1 &&
           wall.joints() == std::vector<Connection>{{'R', wall.owner[contact], 1}};
}

int exhaustive() {
    unsigned cases = 0, released = 0, loose = 0;
    for (bool dual : {false, true}) {
        for (unsigned mask = 0; mask < (1u << hanger); ++mask) {
            Wall wall(0);
            if (dual) wall.feet.insert(4);
            Members feet = wall.feet;
            Members removed;
            std::vector<CellEdit> edits;
            for (int i = 0; i < hanger; ++i) {
                if (!(mask & (1u << i))) continue;
                removed.insert(i);
                feet.erase(i);
                edits.push_back({wall.cell(i), 0});
            }
            const auto result = compare(wall, edits);
            if (!result || !consistent(wall, *result, removed, feet)) {
                std::fprintf(stderr, "T2 mismatch: dual=%d mask=%u\n", int(dual), mask);
                return 1;
            }
            ++cases;
            released += !result->detached.empty();
            loose += !result->kept.contains(hanger);
        }
    }
    std::printf("T2 oracle: %u cases passed, %u with detached groups, %u with detached hanger\n",
                cases, released, loose);
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string_view{argv[1]} == "--exhaustive") return exhaustive();
    if (argc != 1) {
        std::fprintf(stderr, "用法: %s [--exhaustive]\n", argv[0]);
        return 2;
    }
    run(0);
    run(16);
}
