#pragma once

#include "aymm/Pet.hpp"
#include "aymm/ActionState.hpp"
#include "aymm/Choir.hpp"
#include <array>
#include <memory>
#include <cairo/cairo.h>

namespace aymm {

struct Coat { unsigned fur, shade; };
inline constexpr std::array<Coat, 6> coats{{
    {0xfffaf4, 0xdcd9e4}, {0xe9a46e, 0xb96c47}, {0x9caab9, 0x687889},
    {0xc8ae9c, 0x927c77}, {0xe6cda1, 0xb79975}, {0x292832, 0x484755}
}};

// Built-in fallback renderer used when no PNG sprite sheet is configured.
// Draws a small cat with Cairo paths so we ship a recognizable pet without
// any image asset (and without inheriting any third-party sprite license).
//
// (cx, cy) is the pet center in the current cairo coordinate space.
// `frame` should advance once per state-machine tick — used for tail wag and
// run-cycle leg alternation.
void draw_procedural_cat(cairo_t* cr,
                         double cx, double cy,
                         double scale,
                         PetState state,
                         Direction direction,
                         int frame, bool santa_hat = false, Coat coat = coats.front(),
                         double paw_reach = -1.0, ActionState::Effect action = ActionState::Effect::None,
                         ChoirPose choir = ChoirPose::Off);

class CatRenderer {
public:
    CatRenderer(double scale, Coat coat) : scale_(scale), coat_(coat) {}
    void draw(cairo_t* cr, Vec2 position, PetState state, Direction direction,
              int frame, bool santa_hat, double reach = -1, ActionState::Effect action = ActionState::Effect::None,
              ChoirPose choir = ChoirPose::Off);
    void sing(cairo_t* cr, Vec2 position, Direction direction, int frame, bool santa_hat, ChoirPose choir) {
        draw(cr, position, PetState::Idle, direction, frame, santa_hat, -1, ActionState::Effect::None, choir);
    }

private:
    struct Release { void operator()(cairo_surface_t* s) const { cairo_surface_destroy(s); } };
    double scale_;
    Coat coat_;
    bool festive_ = false;
    using Image = std::unique_ptr<cairo_surface_t, Release>;
    std::array<Image, 9> sleeping_;
    std::array<Image, 8> stride_;
    Image pose_;
    PetState last_state_ = PetState::Idle;
    int last_frame_ = -1;
    double last_reach_ = -1;
    ActionState::Effect last_action_ = ActionState::Effect::None;
    ChoirPose last_choir_ = ChoirPose::Off;
};

} // namespace aymm
