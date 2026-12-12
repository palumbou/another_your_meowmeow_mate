#pragma once

#include "aymm/OverlaySurface.hpp"
#include "aymm/Pet.hpp"
#include <cairo/cairo.h>
#include <ctime>
#include <memory>

namespace aymm {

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

class TreeRenderer {
public:
    void draw(cairo_t* cr, ChristmasTree tree, int frame, bool playing, bool focus);

private:
    struct Release { void operator()(cairo_surface_t*) const; };
    std::unique_ptr<cairo_surface_t, Release> image_;
    int phase_ = -1;
};

} // namespace aymm
