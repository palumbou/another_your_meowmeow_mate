#pragma once

#include <string>
#include <string_view>

namespace aymm {

// User-facing greetings and labels for the current account.
class UserPersona {
public:
    virtual ~UserPersona() = default;

    static const UserPersona& active();
    static bool is_queen_account();

    std::string_view greeting()       const { return greeting_;       }
    std::string_view tooltip_prefix() const { return tooltip_prefix_; }
    std::string_view honorific()      const { return honorific_;      }

    virtual std::string format_phase_tooltip(std::string_view phase_label,
                                             std::string_view time_remaining,
                                             bool paused) const;

protected:
    UserPersona(std::string_view greeting,
                std::string_view tooltip_prefix,
                std::string_view honorific)
        : greeting_(greeting), tooltip_prefix_(tooltip_prefix), honorific_(honorific) {}

private:
    std::string_view greeting_;
    std::string_view tooltip_prefix_;
    std::string_view honorific_;
};

} // namespace aymm
