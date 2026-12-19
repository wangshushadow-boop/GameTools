#include <gametools/attributes/value.hpp>

int main() {
    using namespace gametools::attributes;
    const Modifier effects[]{{ModifierKind::Flat, 20}, {ModifierKind::RateBp, 2500}};
    const auto result = evaluate(100, effects, 0, 200);
    return result.status == ValueStatus::Success && result.value == 150 ? 0 : 1;
}
