#include <gametools/attributes/value.hpp>
#include <algorithm>
#include <array>

int main() {
    using namespace gametools::attributes;
    using enum ModifierKind;
    const auto valid = [](ValueResult result, int expected) {
        return result.status == ValueStatus::Success && result.value == expected;
    };
    std::array bonuses{Modifier{Flat, 20}, Modifier{RateBp, 2500}};
    if (!valid(evaluate(100, bonuses, 0, 200), 150) || !valid(evaluate(100, bonuses, 0, 140), 140)) return 1;
    std::reverse(bonuses.begin(), bonuses.end());
    if (!valid(evaluate(100, bonuses, 0, 200), 150) || !valid(evaluate(10, {}, 15, 20), 15)) return 2;
    if (!valid(evaluate(100, std::array{Modifier{RateBp, -10000}}, 0, 500), 0) ||
        !valid(evaluate(10, std::array{Modifier{Flat, -11}, Modifier{RateBp, -10001}}, 1, 50), 1) ||
        !valid(evaluate(9, std::array{Modifier{RateBp, 2000}}, 0, 20), 10)) return 3;
    if (!valid(evaluate(INT32_MAX, std::array{Modifier{Flat, INT32_MAX}}, 0, INT32_MAX), INT32_MAX)) return 4;

    const auto invalid = [](ValueResult result) {
        return result.status == ValueStatus::InvalidInput && result.value == 0;
    };
    if (!invalid(evaluate(-1, {}, 0, 1)) || !invalid(evaluate(0, {}, -1, 1)) ||
        !invalid(evaluate(1, {}, 1, 0)) ||
        !invalid(evaluate(1, std::array{Modifier{static_cast<ModifierKind>(2), 1}}, 0, 1))) return 5;

    const Modifier excessive[]{{Flat, INT32_MAX}, {RateBp, INT32_MAX}};
    auto current = 100;
    const auto rejected = evaluate(INT32_MAX, excessive, 0, 10);
    if (rejected.status == ValueStatus::Success) current = rejected.value;
    if (rejected.status != ValueStatus::Overflow || rejected.value != 0 || current != 100) return 6;
    for (int i = 0; i < 100; ++i) {
        if (!valid(evaluate(current, bonuses, 0, 200), 150) || !valid(evaluate(current, {}, 0, 200), 100))
            return 7;
    }
    return 0;
}
