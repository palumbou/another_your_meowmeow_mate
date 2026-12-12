#pragma once

#include "aymm/CursorProvider.hpp"
#include "aymm/Pet.hpp"
#include "aymm/PetScene.hpp"
#include <random>

namespace aymm {

class CursorChaseBehavior {
public:
    CursorChaseBehavior(Pet& pet, CursorProvider& provider, std::minstd_rand& random)
        : pet_(pet), provider_(provider), random_(random) {}

    // Polls the cursor and updates the pet's target.
    void update(Pet::Clock::time_point now, const std::optional<ChristmasTree>& tree = {});
    void leave_tree();
    std::optional<TreeSide> playing_side() const;

private:
    Pet& pet_;
    CursorProvider& provider_;
    std::minstd_rand& random_;
    std::optional<CursorPos> previous_;
    Pet::Clock::time_point moved_{};
    std::optional<TreeSide> side_;
    std::optional<Pet::Clock::time_point> arrived_;
};

} // namespace aymm
