#include "aymm/UserPersona.hpp"

namespace aymm {

namespace {

class NeutralPersona : public UserPersona {
public:
    NeutralPersona() : UserPersona("Welcome back", "Pomodoro", "") {}
};

} // namespace

std::string UserPersona::format_phase_tooltip(std::string_view phase_label,
                                              std::string_view time_remaining,
                                              bool paused) const {
    std::string out;
    out.reserve(tooltip_prefix_.size() + phase_label.size() + time_remaining.size() + 32);
    out.append(tooltip_prefix_).append(": ").append(phase_label);
    if (paused) out.append(" (paused)");
    out.append(" — ").append(time_remaining).append(" remaining");
    return out;
}

const UserPersona& UserPersona::active() {
    static const NeutralPersona neutral;
    return neutral;
}

} // namespace aymm
