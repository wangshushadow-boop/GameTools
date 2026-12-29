#include <gametools/combat/contribution.hpp>
#include <cmath>
#include <initializer_list>
#include <limits>

int main() {
    using namespace gametools::combat;
    constexpr auto open = Deadline::Exclusive;
    constexpr auto closed = Deadline::Inclusive;
    constexpr Contribution edge{3, 3, 15., 15., 25., 25., closed};
    if (!qualifies_for_credit(edge) || qualifies_for_credit({3, 3, 15., 15., 25., 25., open})) return 1;
    if (!qualifies_for_credit({3, 3, std::nextafter(15., 0.), 15., 25., 25., open}) ||
        qualifies_for_credit({3, 3, std::nextafter(15., 16.), 15., 25., 25., closed}) ||
        qualifies_for_credit({3, 3, 14., 15., std::nextafter(25., 26.), 25., closed})) return 2;
    if (qualifies_for_credit({3, 4, 1., 2., 0., 0., open}) ||
        qualifies_for_credit({0, 0, 1., 2., 0., 0., closed}) ||
        qualifies_for_credit({3, 3, 1., 2., 0., 0., static_cast<Deadline>(9)})) return 3;
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();
    for (double bad : {-1., nan, inf}) {
        if (qualifies_for_credit({1, 1, bad, 2., 0., 1., open}) ||
            qualifies_for_credit({1, 1, 0., bad, 0., 1., closed}) ||
            qualifies_for_credit({1, 1, 0., 2., bad, 1., open}) ||
            qualifies_for_credit({1, 1, 0., 2., 0., bad, closed})) return 4;
    }
    if (!qualifies_for_credit({1, 1, 0., 0., 0., 0., closed}) || !qualifies_for_credit(edge)) return 5;
    return 0;
}
