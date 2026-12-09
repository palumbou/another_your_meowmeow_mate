#include "aymm/UserPersona.hpp"

#include <cctype>
#include <cstdlib>
#include <pwd.h>
#include <string>
#include <unistd.h>

namespace aymm {

namespace {

class NeutralPersona : public UserPersona {
public:
    NeutralPersona() : UserPersona("Welcome back", "Pomodoro", "") {}
};

#ifdef AYMM_QUEEN_MODE
// Case-insensitive match of common Bianca variants. Kept tiny on purpose so
// false positives stay rare (we don't want to greet random users as Queen).
bool is_bianca(std::string_view name) {
    auto lower = [](std::string s) {
        for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string n = lower(std::string(name));
    return n == "bianca" || n == "bianchina" || n == "queenbianca";
}
#endif

class QueenPersona : public UserPersona {
public:
    QueenPersona() : UserPersona("Welcome back, Queen", "Queen's Pomodoro", ", Queen") {}
};

} // namespace

std::string current_username() {
    if (const char* u = std::getenv("USER"); u && *u) return u;
    if (auto* pw = ::getpwuid(::getuid()); pw && pw->pw_name) return pw->pw_name;
    return {};
}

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
    static const bool queen = [] {
        const auto* pw = ::getpwuid(::geteuid());
        return pw && pw->pw_name && std::string_view(pw->pw_name) == "bianca";
    }();
    return queen;
}

const UserPersona& UserPersona::active() {
    static const QueenPersona  queen;
    static const NeutralPersona neutral;
    if (is_queen_account()) return queen;
#ifdef AYMM_QUEEN_MODE
    if (is_bianca(current_username())) return queen;
#endif
    return neutral;
}

} // namespace aymm
