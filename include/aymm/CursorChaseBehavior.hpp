#pragma once

#include "aymm/CursorProvider.hpp"
#include "aymm/Pet.hpp"

namespace aymm {

class CursorChaseBehavior {
public:
    CursorChaseBehavior(Pet& pet, CursorProvider& provider) : pet_(pet), provider_(provider) {}

    // Polls the cursor and updates the pet's target.
    void update(Pet::Clock::time_point now, std::optional<Vec2> idle_spot = {});

private:
    Pet& pet_;
    CursorProvider& provider_;
    std::optional<CursorPos> previous_;
    Pet::Clock::time_point moved_{};
};

} // namespace aymm
