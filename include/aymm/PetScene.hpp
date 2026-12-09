#pragma once

#include "aymm/OverlaySurface.hpp"
#include "aymm/Pet.hpp"
#include <ctime>

typedef struct _cairo cairo_t;

namespace aymm {

struct PetScene {
    bool christmas;
    bool queen;
};

// The base of the tree and the spot where the main cat can reach the bauble.
struct ChristmasTree {
    int x, y;
    static ChristmasTree place(Rect output);
    Vec2 play_spot() const { return {x - 99.0, y - 45.0}; }
    std::array<Rect, 6> hit_areas() const;
};

bool is_christmas(std::time_t when);
double tree_paw_reach(int frame);
void draw_christmas_tree(cairo_t* cr, ChristmasTree tree, int frame, bool playing, bool focus);
void draw_queen(cairo_t* cr, int frame, bool festive, bool focus);

} // namespace aymm
