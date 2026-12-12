#pragma once

#include "aymm/OverlaySurface.hpp"
#include "aymm/Pet.hpp"
#include <array>
#include <cairo/cairo.h>
#include <ctime>
#include <memory>
#include <optional>

namespace aymm {

enum class TreeSide { Left, Right };

// Coordinates are relative to the bottom centre of the pot.
struct ChristmasTree {
    int x, y;
    Rect output{};
    static ChristmasTree place(Rect output);
    void move_to(Rect screen, double base_x, double base_y);
    bool contains(double gx, double gy) const;
    bool has_room(TreeSide side) const;
    Vec2 play_spot(TreeSide side) const;
    std::array<Rect, 11> hit_areas() const;
};

bool is_christmas(std::time_t when);
double tree_paw_reach(int frame);
void draw_christmas_tree(cairo_t* cr, ChristmasTree tree, int frame,
                         std::optional<TreeSide> playing, bool focus);

class TreeRenderer {
public:
    void draw(cairo_t* cr, ChristmasTree tree, int frame, std::optional<TreeSide> playing, bool focus);

private:
    struct Release { void operator()(cairo_surface_t*) const; };
    std::unique_ptr<cairo_surface_t, Release> image_;
    int phase_ = -1;
    std::optional<TreeSide> playing_;
};

} // namespace aymm
