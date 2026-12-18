#include <gametools/building/placement.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    using namespace gametools::building;
    static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53);
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    if (!input) return 2;
    constexpr std::array<SlotId, 1> slots{7};
    std::size_t rows = 0, rejected = 0, first = 0, second = 0, failures = 0;
    for (std::string line; std::getline(input, line);) {
        ++rows;
        std::istringstream in(line);
        std::string kind;
        std::array<double, 10> fields{};
        in >> kind >> std::hex;
        for (auto& d : fields) {
            std::uint64_t word;
            if (!(in >> word)) return 2;
            d = std::bit_cast<double>(word);
        }
        std::uint64_t expected;
        char extra;
        if (!(in >> std::dec >> expected) || (in >> extra)) return 2;
        if (expected == 0) ++rejected;
        else if (expected == 11) ++first;
        else if (expected == 22) ++second;
        else return 2;
        const PlacementRequest request{{fields[0], fields[1], fields[2]}, fields[9], 0, 1, true};
        std::array<Candidate, 2> candidates{
            Candidate{11, {fields[3], fields[4], fields[5]}, 0, slots, {}, true},
            Candidate{22, {fields[6], fields[7], fields[8]}, 0, slots, {}, true}
        };
        for (int pass = 0; pass < 2; ++pass) {
            if (pass) std::ranges::reverse(candidates);
            const auto result = plan_placement(request, candidates, {});
            const bool ok = expected == 0
                ? result.status == PlacementStatus::NoCandidate && result.slots.empty() && result.joints.empty()
                : result.status == PlacementStatus::Success && result.candidate_id == expected;
            if (!ok && ++failures <= 10) {
                std::cerr << "B1 exact mismatch row=" << rows << " reverse=" << pass
                          << " status=" << int(result.status) << " id=" << result.candidate_id
                          << " expected=" << expected << " case=" << line << '\n';
            }
        }
    }
    if (!input.eof() || rows < 5000 || !rejected || !first || !second) return 2;
    std::cout << "B1 exact rows=" << rows << " calls=" << 2 * rows
              << " NoCandidate=" << rejected << " id11=" << first << " id22=" << second
              << " mismatches=" << failures << '\n';
    return failures == 0 ? 0 : 1;
}
