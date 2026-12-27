#include <gametools/skill/eligibility.hpp>

int main() {
    using namespace gametools::skill;
    if (check_learn(false, true, 10) != LearnStatus::Success) return 1;
    const auto cast = check_cast(true, false, 25, 25, 0);
    return cast.status == CastStatus::Success && cast.spend == 25 ? 0 : 2;
}
