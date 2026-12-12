#include "aymm/CursorChaseBehavior.hpp"
#include "aymm/PetScene.hpp"
#include <cmath>
#include <cstdio>

namespace {
class Pointer final : public aymm::CursorProvider {
public:
    aymm::CursorPos position{420, 160};
    std::optional<aymm::CursorPos> poll() override { return position; }
    const char* name() const override { return "test"; }
};
}

int main() {
    using namespace aymm;
    using namespace std::chrono;
    Pointer pointer;
    Pet cat;
    CursorChaseBehavior chase(cat, pointer);
    const auto tree = ChristmasTree::place({-800, 0, 800, 600});
    const Vec2 spot = tree.play_spot();
    cat.position = spot;
    auto now = Pet::Clock::now();
    for (int i = 0; i < 540; ++i) {
        chase.update(now, spot);
        now += milliseconds(33);
    }
    if (std::hypot(cat.position.x - spot.x, cat.position.y - spot.y) > 1.0) {
        std::fputs("The cat did not return to the bauble\n", stderr);
        return 1;
    }
    pointer.position = {200, 200};
    chase.update(now, spot);
    if (cat.target.x != 200 || cat.target.y != 200) return 1;
    chase.update(now + seconds(20));  // after the season ends
    if (cat.target.x != 200 || cat.target.y != 200) return 1;
    bool hits_ornament = false;
    for (Rect r : tree.hit_areas()) {
        hits_ornament |= r.contains(tree.x - 56, tree.y - 28);
        if (r.contains(spot.x, spot.y)) return 1;
    }
    return hits_ornament ? 0 : 1;
}
