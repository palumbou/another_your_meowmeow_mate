#include "aymm/PomodoroTimer.hpp"

using namespace aymm;

int main() {
    PomodoroConfig config;
    config.sessions_before_long_break = 0;
    config.study_minutes = -1;
    PomodoroTimer timer(config);
    timer.start();
    if (timer.config().study_minutes != 25) return 1;
    for (int i = 1; i <= 4; ++i) {
        timer.pause();
        timer.skip();
        if (timer.phase() != (i == 4 ? PomodoroPhase::LongBreak : PomodoroPhase::Break)) return 1;
        timer.skip();
        if (timer.phase() != PomodoroPhase::Focus) return 1;
    }
    config.study_minutes = 2 * 24 * 60;
    PomodoroTimer long_session(config);
    long_session.start();
    long_session.skip();
    return long_session.phase() == PomodoroPhase::Break ? 0 : 1;
}
