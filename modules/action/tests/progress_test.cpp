#include <gametools/action/progress.hpp>

int main() {
    gametools::action::ProgressDeadline timer{10.};
    if (timer.advance(10., 5., 1, false) || timer.advance(9., 0., 1, false) ||
        timer.advance(9., 5., 0, false) || timer.until != 10. || timer.step || timer.finished) return 1;
    if (!timer.advance(9., 5., 2, false) || timer.until != 14. ||
        timer.advance(11., 5., 2, false) || timer.advance(12., 5., 1, false)) return 2;
    if (!timer.advance(13., 5., 0, true) || timer.step != 2 || timer.advance(17., 5., 3, false) ||
        timer.advance(17., 5., 0, true) || !timer.expired(18.) || timer.expired(17.)) return 3;
}
