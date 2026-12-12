#include "aymm/CursorChaseBehavior.hpp"
#include <algorithm>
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
    std::minstd_rand random{42};
    CursorChaseBehavior chase(cat, pointer, random);
    const auto tree = ChristmasTree::place({-800, 0, 800, 600});
    if (tree.x != -400 || tree.y != 574 || !tree.contains(-400, 480)) return 1;
    auto moved = tree;
    moved.move_to({0, -600, 800, 600}, 200, -300);
    if (!moved.contains(200, -385) || moved.contains(-400, 480)) return 1;
    for (auto edge : {TreeSide::Left, TreeSide::Right}) {
        moved.move_to(moved.output, edge == TreeSide::Left ? -200 : 990, -700);
        const auto free = edge == TreeSide::Left ? TreeSide::Right : TreeSide::Left;
        if (moved.y < -405 || moved.has_room(edge) || !moved.has_room(free)) return 1;
        Pet visitor;
        visitor.position = moved.play_spot(free);
        CursorChaseBehavior at_edge(visitor, pointer, random);
        const auto start = Pet::Clock::now();
        at_edge.update(start, moved);
        at_edge.update(start + 6s, moved);
        if (at_edge.playing_side() != free) return 1;
    }
    cat.position = tree.play_spot(TreeSide::Left);
    auto now = Pet::Clock::now();
    for (int i = 0; i < 150; ++i) {
        chase.update(now, tree);
        if (chase.playing_side() || cat.target.x != pointer.position.x) return 1;
        now += 33ms;
    }
    now += 50ms;
    bool left = false, right = false;
    for (int visit = 0; visit < 16; ++visit) {
        chase.update(now, tree);
        const auto spot = cat.target;
        const auto deadline = now + 10s;
        while (!chase.playing_side() && now < deadline) {
            now += 33ms;
            chase.update(now, tree);
            if (cat.target.x != spot.x || cat.target.y != spot.y) {
                std::fputs("Changed bauble while approaching the tree\n", stderr);
                return 1;
            }
        }
        const auto side = chase.playing_side();
        if (!side || tree.play_spot(*side).x != spot.x ||
            std::hypot(cat.position.x - spot.x, cat.position.y - spot.y) > 1.0) return 1;
        if (cat.fsm.direction() != (*side == TreeSide::Left ? Direction::E : Direction::W)) return 1;
        left |= *side == TreeSide::Left;
        right |= *side == TreeSide::Right;
        chase.update(now + 6s, tree);
        if (chase.playing_side() || cat.fsm.state() != PetState::Sleep) return 1;
        now += 10s;
    }
    if (!left || !right) return 1;
    chase.update(now, tree);
    pointer.position = {200, 200};
    chase.update(now + 33ms, tree);
    if (chase.playing_side() || cat.target.x != 200 || cat.target.y != 200) return 1;
    chase.update(now + 20s);  // after the season ends
    if (cat.target.x != 200 || cat.target.y != 200) return 1;

    const auto areas = tree.hit_areas();
    const auto hits = [&](Vec2 p) {
        return std::any_of(areas.begin(), areas.end(), [&](Rect r) { return r.contains(p.x, p.y); });
    };
    for (const auto side : {TreeSide::Left, TreeSide::Right}) {
        const double sign = side == TreeSide::Left ? -1 : 1;
        if (hits(tree.play_spot(side)) || !hits({tree.x + sign * 31, tree.y - 100.0}) ||
            !hits({tree.x + sign * 46, tree.y - 64.0}) ||
            !hits({tree.x + sign * 58, tree.y - 24.0})) return 1;
    }
    return 0;
}
