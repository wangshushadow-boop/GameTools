#include <gametools/voxel/edit.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <vector>

using namespace gametools::voxel;
using Cells = std::vector<MaterialId>;
using Batch = std::vector<CellEdit>;
using Table = std::map<Coord, std::size_t>;
constexpr Region region{{-2, -2, -1}, {4, 3, 2}};

// 小坐标允许用浮点向下取整作独立对照，刷新面邻块时直接平移原单元。
Coord block(Coord cell, int size) {
    for (auto& x : cell) x = static_cast<std::int64_t>(std::floor(double(x) / size));
    return cell;
}

struct Expected {
    Cells materials;
    EditStatus status = EditStatus::Success;
    std::vector<CellChange> changes;
    std::set<Coord> changed, refresh;
};

Expected predict(const Table& layout, const Cells& before, const Batch& batch, int size) {
    Expected out;
    out.materials = before;
    std::map<Coord, std::set<MaterialId>> targets;
    for (const auto& edit : batch) {
        if (!layout.contains(edit.cell)) {
            out.status = EditStatus::OutOfBounds;
            return out;
        }
        targets[edit.cell].insert(edit.material);
    }
    for (const auto& [cell, writes] : targets) {
        if (writes.size() > 1) {
            out.status = EditStatus::ConflictingWrites;
            return out;
        }
    }
    // 扫描整份快照生成有序差量，与被测实现的批次处理顺序无关。
    for (const auto& [cell, index] : layout) {
        const auto entry = targets.find(cell);
        if (entry == targets.end()) continue;
        const auto after = *entry->second.begin();
        if (after == before[index]) continue;
        out.materials[index] = after;
        out.changes.push_back({cell, before[index], after});
        out.changed.insert(block(cell, size));
        out.refresh.insert(block(cell, size));
        for (int axis = 0; axis < 3; ++axis) {
            for (int delta : {-1, 1}) {
                auto neighbor = cell;
                neighbor[axis] += delta;
                out.refresh.insert(block(neighbor, size));
            }
        }
    }
    return out;
}

bool matches(const EditResult& result, const Expected& expected) {
    return result.status == expected.status
        && result.changes == expected.changes
        && std::ranges::equal(result.chunks.changed, expected.changed)
        && std::ranges::equal(result.chunks.refresh, expected.refresh);
}

int main() {
    Table layout;
    std::size_t index = 0;
    for (int z = -1; z <= 0; ++z)
        for (int y = -2; y <= 0; ++y)
            for (int x = -2; x <= 1; ++x)
                layout.emplace(Coord{x, y, z}, index++);
    std::map<EditStatus, unsigned> totals;
    unsigned cases = 0, runs = 0;
    const auto verify = [&](const Cells& original, Batch edits, int size) {
        const auto expected = predict(layout, original, edits, size);
        ++cases;
        ++totals[expected.status];
        for (int pass = 0; pass < 2; ++pass) {
            if (pass) std::reverse(edits.begin(), edits.end());
            const auto input = edits;
            auto materials = original;
            const auto preview = plan_edits(region, materials, edits, size);
            const bool plan_ok = materials == original && edits == input && matches(preview, expected);
            const auto applied = apply_edits(region, materials, edits, size);
            if (!plan_ok || materials != expected.materials || edits != input ||
                !matches(applied, expected) || !matches(preview, expected)) {
                std::cerr << "V2 mismatch case=" << cases << " reverse=" << pass << " chunk_size=" << size
                          << " plan_ok=" << plan_ok << " expected=" << int(expected.status)
                          << " preview=" << int(preview.status) << " applied=" << int(applied.status) << '\n';
                return false;
            }
            ++runs;
        }
        return true;
    };

    constexpr MaterialId values[]{0, 42, std::numeric_limits<MaterialId>::max()};
    constexpr Coord probes[]{{-2, -1, 0}, {0, -2, -1}, {1, 0, 0}};
    constexpr Coord outside[]{{-3, 0, 0}, {2, 0, 0}, {0, -3, 0}, {0, 1, 0}, {0, 0, -2}, {0, 0, 1}};
    // 逐点枚举三种初始值、七种写入策略，覆盖重复、无变化与冲突优先级。
    for (int initial = 0; initial < 27; ++initial) {
        for (int actions = 0; actions < 343; ++actions) {
            Cells original(layout.size(), 93);
            Batch batch;
            int state = initial, op = actions;
            for (const auto& p : probes) {
                const auto old = values[state % 3];
                const auto other = values[(state + 1) % 3];
                original[layout.at(p)] = old;
                switch (op % 7) {
                case 0: break;
                case 1: case 2: case 3: batch.push_back({p, values[op % 7 - 1]}); break;
                case 4: batch.insert(batch.end(), {{p, other}, {p, other}}); break;
                case 5: batch.insert(batch.end(), {{p, old}, {p, old}}); break;
                case 6: batch.insert(batch.end(), {{p, old}, {p, other}}); break;
                }
                state /= 3;
                op /= 7;
            }
            for (int size : {1, 2, 3, 16}) {
                if (!verify(original, batch, size)) return 1;
            }
            if (actions % 11 == 0) {
                batch.push_back({outside[(initial + actions) % 6], 0});
                if (!verify(original, batch, 2)) return 1;
            }
        }
    }
    // 全部 24 个槽位都有可辨别的初始值，批次贯穿三轴且重复写入不相邻。
    Cells original(layout.size());
    Batch batch;
    for (const auto& [p, i] : layout) {
        original[i] = static_cast<MaterialId>(i + 1);
        batch.push_back({p, static_cast<MaterialId>(i % 3)});
    }
    batch.push_back(batch.front());
    for (int size : {1, 2, 3, 16}) {
        if (!verify(original, batch, size)) return 1;
    }
    std::cout << "V2 oracle: " << cases << " cases, " << runs << " batches, " << 2 * runs
              << " preview/apply calls passed. Success=" << totals[EditStatus::Success]
              << " OutOfBounds=" << totals[EditStatus::OutOfBounds]
              << " ConflictingWrites=" << totals[EditStatus::ConflictingWrites] << '\n';
}
