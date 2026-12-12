#include "aymm/CursorChaseBehavior.hpp"

namespace aymm {

void CursorChaseBehavior::update(Pet::Clock::time_point now, std::optional<Vec2> idle_spot) {
    if (auto pos = provider_.poll()) {
        if (!previous_ || previous_->x != pos->x || previous_->y != pos->y) moved_ = now;
        previous_ = pos;
        pet_.target.x   = pos->x;
        pet_.target.y   = pos->y;
        pet_.has_target = true;
    }
    if (idle_spot && (!previous_ || now - moved_ >= std::chrono::seconds(5))) {
        pet_.target = *idle_spot;
        pet_.has_target = true;
        pet_.step(now, 1.0);
    } else {
        pet_.step(now);
    }
}

} // namespace aymm
