#include <gametools/skill/eligibility.hpp>

int main() {
    using namespace gametools::skill;
    const auto learn = check_learn(false, true, 10, 10);
    if (learn.status != LearnStatus::Success || learn.debit != 10) return 1;
    const auto cast = check_cast(true, false, 25, 25, 0);
    return cast.status == CastStatus::Success && cast.spend == 25 ? 0 : 2;
}
