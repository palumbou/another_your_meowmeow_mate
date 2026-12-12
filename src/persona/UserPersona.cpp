#include "aymm/UserPersona.hpp"

#include <pwd.h>
#include <unistd.h>

namespace aymm {

namespace {

class NeutralPersona : public UserPersona {
public:
    NeutralPersona() : UserPersona("Welcome back", "Pomodoro", "") {}
};

#ifdef AYMM_QUEEN_MODE
class QueenPersona : public UserPersona {
public:
    QueenPersona() : UserPersona("Welcome back, Queen", "Queen's Pomodoro", ", Queen") {}

    // Override the tooltip shape to use the possessive form requested in the
    // spec: "Queen's focus session — 24:12 remaining".
    std::string format_phase_tooltip(std::string_view phase_label,
                                     std::string_view time_remaining,
                                     bool paused) const override {
        std::string out;
        out.reserve(phase_label.size() + time_remaining.size() + 32);
        out.append("Queen's ").append(phase_label);
        if (paused) out.append(" (paused)");
        out.append(" — ").append(time_remaining).append(" remaining");
        return out;
    }
};
#endif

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

bool UserPersona::is_queen_account() {
#ifdef AYMM_QUEEN_MODE
    static const bool queen = [] {
        const auto* account = ::getpwuid(::geteuid());
        return account && account->pw_name && std::string_view(account->pw_name) == "bianca";
    }();
    return queen;
#else
    return false;
#endif
}

const UserPersona& UserPersona::active() {
#ifdef AYMM_QUEEN_MODE
    static const QueenPersona queen;
    if (is_queen_account()) return queen;
#endif
    static const NeutralPersona neutral;
    return neutral;
}

} // namespace aymm
