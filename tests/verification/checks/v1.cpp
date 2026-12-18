#include <gametools/voxel/chunk.hpp>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace gametools::voxel;

Coord point(std::istream& in) {
    Coord p{};
    in >> p[0] >> p[1] >> p[2];
    return p;
}

std::vector<Coord> list(std::istream& in) {
    std::size_t count{};
    in >> count;
    std::vector<Coord> values(count);
    for (auto& p : values) p = point(in);
    return values;
}

// 每行是操作、块长、输入和期望结果。成功时还要核对逆向操作或完整的块集合。
bool check(std::istream& in, char op, std::int64_t size) {
    bool ok{};
    if (op == 'S') {
        const auto p = point(in);
        in >> ok;
        const auto actual = split_cell(p, size);
        if (!ok) return !actual;
        const auto chunk = point(in);
        const auto local = point(in);
        return actual && actual->chunk == chunk && actual->local == local && join_cell(*actual, size) == p;
    }
    if (op == 'J') {
        const ChunkAddress address{point(in), point(in)};
        in >> ok;
        const auto actual = join_cell(address, size);
        if (!ok) return !actual;
        if (!actual || *actual != point(in)) return false;
        const auto back = split_cell(*actual, size);
        return back && back->chunk == address.chunk && back->local == address.local;
    }
    if (op == 'U') {
        auto cells = list(in);
        const auto before = cells;
        in >> ok;
        const auto actual = affected_chunks(cells, size);
        if (before != cells) return false;
        if (!ok) return !actual;
        const auto changed = list(in);
        const auto refresh = list(in);
        return actual && actual->changed == changed && actual->refresh == refresh;
    }
    if (op == 'I') {
        const auto local = point(in);
        in >> ok;
        const auto actual = local_index(local, size);
        if (!ok) return !actual;
        std::int64_t i{};
        in >> i;
        return actual == i && local_coord(i, size) == local;
    }
    if (op == 'C') {
        std::int64_t i{};
        in >> i >> ok;
        const auto actual = local_coord(i, size);
        if (!ok) return !actual;
        return actual && *actual == point(in) && local_index(*actual, size) == i;
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "用法: " << argv[0] << " <vectors.txt>\n";
        return 2;
    }
    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "无法读取 V1 对照数据: " << argv[1] << '\n';
        return 2;
    }
    std::size_t rows = 0;
    std::size_t splits = 0, joins = 0, updates = 0, indices = 0, coords = 0;
    for (std::string line; std::getline(file, line);) {
        std::istringstream in(line);
        char op{}, extra{};
        std::int64_t size{};
        ++rows;
        if (!(in >> op >> size) || !check(in, op, size) || !in || (in >> extra)) {
            std::cerr << "V1 mismatch at row " << rows << ": " << line << '\n';
            return 1;
        }
        splits += op == 'S';
        joins += op == 'J';
        updates += op == 'U';
        indices += op == 'I';
        coords += op == 'C';
    }
    if (!file.eof() || !splits || !joins || !updates || !indices || !coords) {
        std::cerr << "V1 对照数据不完整: " << argv[1] << '\n';
        return 2;
    }
    std::cout << "V1 oracle: " << rows << " cases passed (split=" << splits << ", join=" << joins
              << ", updates=" << updates << ", local_index=" << indices << ", local_coord=" << coords << ")\n";
}
