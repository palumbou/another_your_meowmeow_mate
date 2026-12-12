#include "aymm/CursorChaseBehavior.hpp"

#include <cmath>

namespace aymm {

void CursorChaseBehavior::leave_tree() {
    side_.reset();
    arrived_.reset();
}

std::optional<TreeSide> CursorChaseBehavior::playing_side() const {
    if (!arrived_ || pet_.fsm.state() != PetState::Idle) return {};
    return side_;
}

void CursorChaseBehavior::update(Pet::Clock::time_point now, const std::optional<ChristmasTree>& tree) {
    using namespace std::chrono_literals;
    const auto pos = provider_.poll();
    if (pos) {
        if (!previous_ || previous_->x != pos->x || previous_->y != pos->y) moved_ = now;
        previous_ = pos;
    }
    if (!tree || (previous_ && now - moved_ < 5s)) {
        if (pos) {
            pet_.target = {double(pos->x), double(pos->y)};
            pet_.has_target = true;
        } else if (side_) {
            pet_.has_target = false;
            pet_.fsm.set_state(PetState::Idle, now);
        }
        leave_tree();
        pet_.step(now);
        return;
    }

    // Pick once per visit. Travel time must not eat into play or nap time.
    constexpr auto play = 6s, nap = 4s;
    if (!side_ || (arrived_ && now - *arrived_ >= play + nap)) {
        const bool left = tree->has_room(TreeSide::Left);
        const bool right = tree->has_room(TreeSide::Right);
        if (left != right)
            side_ = left ? TreeSide::Left : TreeSide::Right;
        else
            side_ = std::bernoulli_distribution{}(random_) ? TreeSide::Left : TreeSide::Right;
        arrived_.reset();
    }
    pet_.target = tree->play_spot(*side_);
    if (std::hypot(pet_.position.x - pet_.target.x, pet_.position.y - pet_.target.y) > 1.0) {
        arrived_.reset();
        pet_.has_target = true;
        pet_.step(now, 1.0);
        return;
    }
    if (!arrived_) arrived_ = now;
    pet_.has_target = false;
    pet_.fsm.set_state(now - *arrived_ < play ? PetState::Idle : PetState::Sleep, now);
    pet_.fsm.set_direction(*side_ == TreeSide::Left ? Direction::E : Direction::W, now);
    pet_.fsm.tick(now, false);
}

} // namespace aymm
