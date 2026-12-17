#include "aymm/ProceduralCat.hpp"
#include "Illustration.hpp"

#include <cairo/cairo.h>
#include <algorithm>
#include <cmath>

namespace aymm {

namespace {

using namespace illustration;

// Default art faces EAST (head on +x). Mirror for any direction whose
// horizontal component is negative — that is W, NW, SW. Pure N/S keep the
// current heading; we don't bother flipping head-up/down for those.
bool faces_west(Direction d) {
    return d == Direction::W || d == Direction::NW || d == Direction::SW;
}

// The upper lip stays just below the nose. The lower jaw opens on the vowel,
// then the corners draw together for the rounded end of the meow.
void draw_singing_mouth(cairo_t* cr, ChoirPose pose, unsigned detail) {
    const bool rounded = pose == ChoirPose::Round;
    const double width = rounded ? 0.94 : pose == ChoirPose::Open ? 1.76 : 1.49;
    const double height = rounded ? 1.94 : pose == ChoirPose::Open ? 2.45 : 1.04;
    cairo_save(cr);
    cairo_translate(cr, 1.22, 2.07);
    cairo_rotate(cr, -0.07);
    cairo_move_to(cr, -width, 0.12);
    cairo_curve_to(cr, -width * 0.62, 0.29, -0.32, 0.23, 0, -0.15);
    cairo_curve_to(cr, 0.34, 0.18, width * 0.7, 0.26, width, 0.12);
    cairo_curve_to(cr, width, height * 0.68, width * 0.55, height, 0, height);
    cairo_curve_to(cr, -width * 0.62, height, -width, height * 0.62, -width, 0.12);
    cairo_close_path(cr);
    color(cr, 0x692f49);
    cairo_fill_preserve(cr);
    color(cr, detail);
    cairo_set_line_width(cr, 0.31);
    cairo_stroke_preserve(cr);
    cairo_clip(cr);
    oval(cr, -0.04, height * 1.06, width * 0.89, height * 0.49, 0xfa8d9c);
    cairo_restore(cr);
}

// One three-quarter face for all poses. Keeping the eyes and ear markings in
// head coordinates makes them follow the nod of a stride or the sleeping tilt.
void draw_head(cairo_t* cr, bool eyes_closed, bool santa_hat, Coat coat, ChoirPose choir = ChoirPose::Off) {
    const auto [fur, shade] = coat;
    const bool dark = fur == coats.back().fur;
    const unsigned detail = dark ? 0xe7deda : ink;
    cairo_move_to(cr, -6.3, -1.7);
    cairo_curve_to(cr, -7.0, -4.4, -7.3, -8.6, -6.4, -8.9);
    cairo_curve_to(cr, -5.7, -9.1, -3.2, -7.0, -2.0, -5.9);
    cairo_curve_to(cr, -0.5, -6.4, 1.0, -6.3, 2.3, -6.0);
    cairo_curve_to(cr, 4.2, -7.8, 5.7, -9.0, 6.3, -8.6);
    cairo_curve_to(cr, 7.0, -7.8, 6.4, -4.1, 6.0, -2.7);
    cairo_curve_to(cr, 6.8, -1.3, 6.9, -0.3, 6.7, 0.8);
    cairo_line_to(cr, 7.5, 1.6);
    cairo_line_to(cr, 6.5, 1.9);
    cairo_line_to(cr, 7.1, 2.7);
    cairo_curve_to(cr, 4.4, 5.7, -2.4, 6.5, -5.6, 3.8);
    cairo_line_to(cr, -7.2, 3.2);
    cairo_line_to(cr, -6.2, 2.4);
    cairo_line_to(cr, -7.8, 1.7);
    cairo_curve_to(cr, -7.0, 1.3, -6.8, 1.0, -6.5, 0.6);
    cairo_close_path(cr);
    outline(cr, fur);

    cairo_move_to(cr, -5.9, -7.6);
    cairo_curve_to(cr, -5.2, -7.3, -3.9, -6.0, -3.3, -5.3);
    cairo_curve_to(cr, -4.4, -5.0, -5.0, -4.3, -5.7, -3.7);
    cairo_close_path(cr);
    cairo_move_to(cr, 5.7, -7.4);
    cairo_curve_to(cr, 5.9, -6.8, 5.6, -5.3, 5.3, -4.4);
    cairo_line_to(cr, 3.4, -5.3);
    cairo_close_path(cr);
    fill(cr, pink);

    // The cheek shadow and forehead markings follow the coat.
    cairo_move_to(cr, -6.3, 2.0);
    cairo_curve_to(cr, -4.9, 4.2, -2.0, 4.9, 1.6, 4.7);
    cairo_curve_to(cr, -1.1, 5.7, -4.7, 5.0, -5.8, 3.5);
    cairo_line_to(cr, -6.6, 3.2);
    cairo_line_to(cr, -5.6, 2.6);
    cairo_close_path(cr);
    fill(cr, shade);
    cairo_move_to(cr, -2.1, -5.6);
    cairo_curve_to(cr, -1.6, -4.6, -0.9, -4.0, 0.0, -3.8);
    cairo_line_to(cr, -0.8, -5.7);
    cairo_close_path(cr);
    cairo_move_to(cr, 0.2, -5.7);
    cairo_line_to(cr, 1.2, -4.45);
    cairo_line_to(cr, 1.2, -5.65);
    cairo_close_path(cr);
    fill(cr, shade);

    oval(cr, -4.1, 1.45, 1.35, 0.64, 0xf6d5d0);
    oval(cr, 5.2, 1.25, 0.93, 0.53, 0xf6d5d0);
    for (double x : {-2.15, 3.70}) {
        if (eyes_closed) {
            cairo_move_to(cr, x - 1.35, -0.72);
            cairo_curve_to(cr, x - 0.64, 0.20, x + 0.28, 0.38, x + 1.10, -0.55);
            stroke(cr, detail, 0.48);
        } else {
            oval(cr, x, -0.76, 1.45, 1.91, ink);
            oval(cr, x + 0.06, -0.55, 1.09, 1.48, dark ? 0xeac16a : 0x83c8c0);
            oval(cr, x + 0.22, -1.05, 0.72, 1.16, 0x323845);
            oval(cr, x - 0.34, -1.72, 0.47, 0.43, 0xffffff);
        }
    }
    cairo_move_to(cr, 0.20, 1.05);
    cairo_curve_to(cr, 0.38, 0.57, 2.02, 0.51, 2.12, 0.98);
    cairo_curve_to(cr, 2.17, 1.27, 1.49, 1.85, 1.22, 1.91);
    cairo_close_path(cr);
    fill(cr, 0xbd7882);
    if (choir == ChoirPose::Off || choir == ChoirPose::Seated) {
        cairo_move_to(cr, 1.24, 1.9);
        cairo_curve_to(cr, 1.2, 2.73, 0.30, 2.93, -0.21, 2.40);
        cairo_move_to(cr, 1.24, 2.03);
        cairo_curve_to(cr, 1.64, 2.61, 2.18, 2.65, 2.62, 2.15);
        stroke(cr, detail, 0.25);
    } else {
        draw_singing_mouth(cr, choir, detail);
    }

    for (int side : {-1, 1}) {
        cairo_move_to(cr, side * 4.95, 1.95);
        cairo_curve_to(cr, side * 6.2, 1.45, side * 7.6, 1.3, side * 8.6, 1.55);
        cairo_move_to(cr, side * 5.1, 2.5);
        cairo_curve_to(cr, side * 6.2, 2.47, side * 7.5, 2.87, side * 8.15, 3.32);
    }
    stroke(cr, dark ? 0xc3bbc5 : 0x8c7d88, 0.24);

    if (santa_hat) {
        cairo_move_to(cr, -5.3, -6.0);
        cairo_curve_to(cr, -4.5, -12.6, -8.7, -11.3, -9.1, -7.65);
        cairo_curve_to(cr, -9.75, -16.7, 0.1, -15.4, 3.8, -6.9);
        cairo_close_path(cr);
        outline(cr, 0xce4651, 0.45);
        cairo_move_to(cr, -5.6, -6.9);
        cairo_curve_to(cr, -3.2, -8.0, 0.5, -8.5, 3.7, -7.75);
        cairo_curve_to(cr, 4.55, -7.45, 4.5, -6.2, 3.75, -5.95);
        cairo_curve_to(cr, 0.4, -6.6, -2.95, -6.13, -5.35, -5.22);
        cairo_curve_to(cr, -6.23, -5.34, -6.23, -6.45, -5.6, -6.9);
        outline(cr, 0xfffaf4, 0.40);
        path_ellipse(cr, -9.12, -7.85, 1.33, 1.4);
        outline(cr, 0xfffaf4, 0.38);
    }
}

void draw_tail(cairo_t* cr, double sweep, Coat coat) {
    cairo_move_to(cr, -5.5, 6.7);
    cairo_curve_to(cr, -11.8, 10.1, -15.1, 4.0, -12.2, 0.5 + sweep);
    cairo_curve_to(cr, -10.1, -2.9 + sweep, -10.0, -4.5 + sweep, -11.4, -5.5 + sweep);
    // Draw both edges from the same curve so the soft tail stays connected.
    color(cr, ink);
    cairo_set_line_width(cr, 3.65);
    cairo_stroke_preserve(cr);
    stroke(cr, coat.shade, 2.65);
}

void draw_leg(cairo_t* cr, double hip, double foot, double floor, bool far, Coat coat) {
    cairo_move_to(cr, hip - 1.45, 5.6);
    cairo_curve_to(cr, hip - 1.5, 8.2, foot - 1.4, floor - 1.75, foot - 1.55, floor - 0.5);
    cairo_curve_to(cr, foot - 1.6, floor + 0.55, foot + 2.1, floor + 0.7, foot + 2.12, floor - 0.6);
    cairo_curve_to(cr, foot + 2.12, floor - 1.2, foot + 1.5, floor - 1.5, foot + 1.0, floor - 1.6);
    cairo_line_to(cr, hip + 1.65, 5.7);
    color(cr, far ? coat.shade : coat.fur);
    cairo_fill_preserve(cr);
    stroke(cr, ink, 0.45);
}

// The shoulder and hip roll forward with the paw. Drawing along the
// centreline keeps the folded wrist and hock as thick as the extended limb.
void walking_leg(cairo_t* cr, double joint, double phase, bool hind, bool far, Coat coat) {
    const double swing = -std::cos(phase);
    const double lift = std::max(0.0, std::sin(phase));
    const double root = joint + 1.15 * swing;
    const double top = 2.45 + 0.42 * std::cos(2 * phase);
    const double bend = (hind ? 1.25 : -0.75) * (1.0 + 0.45 * lift);
    const double knee = root + 1.25 * swing + bend;
    const double paw = joint + 3.65 * swing;
    const double floor = 10.55 - 2.5 * lift - (far ? 0.65 : 0.0);
    const double ankle = paw - 0.35 - (hind ? 0.9 : 0.15) * lift;
    const unsigned color = far ? coat.shade : coat.fur;

    // Draw the outer silhouette first so there are no seams at the joints.
    for (double border : {0.86, 0.0}) {
        const unsigned paint = border > 0 ? ink : color;
        cairo_move_to(cr, root, top);
        cairo_curve_to(cr, root, top + 1.7, knee, 4.9 - lift, knee, 6.05 - lift);
        cairo_curve_to(cr, knee, 7.3 - lift, ankle, floor - 1.4, ankle, floor);
        cairo_line_to(cr, paw + 1.0, floor);
        stroke(cr, paint, 2.18 + border);
        cairo_move_to(cr, root, top);
        cairo_curve_to(cr, root, top + 1.3, knee, 4.75 - lift, knee, 5.55 - lift);
        stroke(cr, paint, (hind ? 3.7 : 2.9) + border);
    }
    if (!far) {
        oval(cr, root, top, hind ? 2.36 : 1.98, 1.88, coat.fur);
        cairo_move_to(cr, paw + 0.55, floor + 0.95);
        cairo_line_to(cr, paw + 0.4, floor + 0.44);
        stroke(cr, coat.shade, 0.28);
    }
}

void draw_walk(cairo_t* cr, int frame, bool turning, bool santa_hat, Coat coat) {
    const double phase = (frame % 8) * (kPi / 4.0);
    const double rise = 0.42 * std::cos(2 * phase);
    walking_leg(cr, -5.7, phase + kPi, true, true, coat);
    walking_leg(cr, 6.2, phase + 1.5 * kPi, false, true, coat);
    cairo_save(cr);
    cairo_translate(cr, 0, rise);
    cairo_move_to(cr, -6.5, 2.8);
    cairo_curve_to(cr, -11.9, 4.4, -15.1, 0.3, -15.1, -3.1);
    cairo_curve_to(cr, -15.1, -5.4, -16.3, -6.5, -17.9, -6.0 + std::sin(phase));
    color(cr, ink);
    cairo_set_line_width(cr, 3.3);
    cairo_stroke_preserve(cr);
    stroke(cr, coat.shade, 2.35);
    // Back, shoulder and chest form one contour beneath the cheek.
    cairo_move_to(cr, -9.1, 3.4);
    cairo_curve_to(cr, -9.7, -1.4, -5.8, -3.0, -2.2, -2.5);
    cairo_curve_to(cr, 1.7, -2.2, 4.6, -2.7, 6.4, -5.3);
    cairo_curve_to(cr, 9.0, -6.0, 11.4, -3.0, 10.1, 0.5);
    cairo_curve_to(cr, 9.4, 4.4, 6.7, 6.4, 3.0, 6.2);
    cairo_curve_to(cr, -0.5, 5.4, -2.2, 5.9, -4.1, 7.1);
    cairo_curve_to(cr, -7.3, 8.4, -9.2, 6.0, -9.1, 3.4);
    outline(cr, coat.fur);
    cairo_move_to(cr, -8.3, 1.8);
    cairo_curve_to(cr, -7.6, 0.0, -6.5, -0.5, -5.9, -0.4);
    cairo_curve_to(cr, -6.6, 0.4, -6.7, 1.1, -6.8, 2.0);
    cairo_close_path(cr);
    cairo_move_to(cr, -5.8, -1.3);
    cairo_curve_to(cr, -4.6, -1.8, -3.8, -1.9, -3.1, -1.8);
    cairo_line_to(cr, -4.8, 0.1);
    cairo_close_path(cr);
    fill(cr, coat.shade);
    cairo_restore(cr);
    walking_leg(cr, -5.8, phase, true, false, coat);
    walking_leg(cr, 6.4, phase + 0.5 * kPi, false, false, coat);
    cairo_save(cr);
    cairo_translate(cr, 7.7 + 0.35 * std::cos(phase), -3.7 + rise);
    cairo_rotate(cr, turning ? -0.12 : 0.045 * std::sin(phase));
    draw_head(cr, false, santa_hat, coat);
    cairo_restore(cr);
}

void draw_awake_cat(cairo_t* cr, PetState state, int frame, bool santa_hat, Coat coat,
                    double reach, ActionState::Effect action, ChoirPose choir) {
    const auto [fur, shade] = coat;
    if (state == PetState::Run || state == PetState::DirectionChange) {
        draw_walk(cr, frame, state == PetState::DirectionChange, santa_hat, coat);
        return;
    }
    const bool eating = action == ActionState::Effect::Food;
    const bool purring = action == ActionState::Effect::Purr;
    const bool scratching = action == ActionState::Effect::Scratch;
    const double beat = 0.5 + 0.5 * std::sin(frame * kPi / 4.0);
    if (scratching) reach = 1.0;
    draw_tail(cr, 1.8 * std::sin(frame * 0.38), coat);
    cairo_save(cr);
    // A pear-shaped haunch and scalloped bib keep the seated profile distinct.
    cairo_move_to(cr, -2.4, -2.5);
    cairo_curve_to(cr, -6.8, -1.9, -10.2, 2.7, -9.1, 7.6);
    cairo_curve_to(cr, -8.4, 11.1, -4.3, 11.5, -1.4, 10.6);
    cairo_curve_to(cr, 1.5, 10.9, 5.7, 10.7, 6.9, 6.4);
    cairo_curve_to(cr, 8.0, 2.2, 5.7, -1.9, 3.2, -2.7);
    cairo_close_path(cr);
    outline(cr, fur);
    cairo_move_to(cr, -8.6, 5.3);
    cairo_curve_to(cr, -8.4, 8.7, -6.1, 9.5, -3.8, 9.1);
    cairo_curve_to(cr, -4.9, 7.9, -5.7, 6.5, -5.3, 5.4);
    cairo_curve_to(cr, -3.1, 8.5, -1.1, 8.6, 0.2, 8.7);
    cairo_curve_to(cr, -1.7, 11.4, -9.0, 11.5, -8.6, 5.3);
    fill(cr, shade);
    draw_leg(cr, 1.05, 1.4, 11.1, true, coat);
    if (reach < 0) {
        draw_leg(cr, 4.95, 5.4, 11.4, false, coat);
    } else {
        const double x = scratching ? 14.4 : 7.4 + 5.3 * reach;
        const double y = scratching ? -2.0 + beat * 5.0 : 8.4 - 4.7 * reach;
        cairo_move_to(cr, 3.7, 4.6);
        cairo_curve_to(cr, 2.8, 10.6, x - 1.4, y + 2.5, x + 0.8, y + 1.0);
        cairo_curve_to(cr, x + 2.3, y - 0.4, x + 0.6, y - 2.0, x - 0.6, y - 1.0);
        cairo_curve_to(cr, x - 2.1, y + 0.2, 6.6, 6.0, 6.2, 4.4);
        outline(cr, fur, 0.45);
    }
    path_ellipse(cr, -4.6, 10.35, 2.75, 1.05);
    outline(cr, fur, 0.38);
    cairo_restore(cr);

    cairo_save(cr);
    if (eating) {
        cairo_translate(cr, 6.7, -1.8 + 2.1 * beat);
        cairo_rotate(cr, 0.33);
    } else {
        cairo_translate(cr, 2.5, -4.0);
        if (purring) cairo_rotate(cr, 0.15 * std::sin(frame * kPi / 6));
    }
    if (state == PetState::Wake) cairo_rotate(cr, -0.10);
    if (choir != ChoirPose::Off) {
        const double lift = choir == ChoirPose::Open ? 1.0 : choir == ChoirPose::Seated ? 0.0 : 0.55;
        cairo_translate(cr, 0, -0.38 * lift);
        cairo_rotate(cr, -0.055 * lift);
    }
    draw_head(cr, purring || (eating && beat > 0.55) || (state == PetState::Idle && frame % 39 == 27),
              santa_hat, coat, choir);
    cairo_restore(cr);
}

void draw_basket_and_curled_cat(cairo_t* cr, int frame, bool santa_hat, Coat coat) {
    const auto [fur, shade] = coat;
    oval(cr, 0, 14.5, 15.6, 2.3, 0xb69b9b);
    path_ellipse(cr, 0, 7.7, 16, 5.2);
    outline(cr, 0xb77e67);
    path_ellipse(cr, 0, 7.0, 15.0, 3.8);
    outline(cr, 0xf6bdc2, 0.32);

    cairo_save(cr);
    const double breath = 0.24 * std::sin(frame * kPi / 8.0);
    cairo_translate(cr, 0, breath);
    path_ellipse(cr, 1.1, 3.9, 11.5, 7.15);
    outline(cr, fur);
    cairo_move_to(cr, 8.2, 1.25);
    cairo_curve_to(cr, 13.1, 5.8, 9.2, 9.6, 2.1, 8.7);
    cairo_curve_to(cr, 6.4, 8.0, 9.6, 6.1, 8.2, 1.25);
    fill(cr, shade);

    cairo_save(cr);
    cairo_translate(cr, -6.1, 3.05);
    cairo_rotate(cr, -0.21);
    cairo_scale(cr, 0.84, 0.84);
    draw_head(cr, true, santa_hat, coat);
    cairo_restore(cr);
    // Curl the tail over the cheek like a small duvet.
    cairo_move_to(cr, 9.7, 4.7);
    cairo_curve_to(cr, 8.7, 8.3, 3.3, 8.9, -0.4, 7.4);
    cairo_curve_to(cr, -3.7, 5.9, -4.7, 6.4, -4.4, 7.5);
    cairo_curve_to(cr, -3.3, 10.9, 6.4, 11.8, 9.5, 8.1);
    cairo_curve_to(cr, 10.5, 6.9, 10.6, 5.5, 9.7, 4.7);
    outline(cr, shade, 0.42);
    cairo_restore(cr);

    // A shallow front lip follows the cushion below the chin.
    cairo_move_to(cr, -16.0, 7.7);
    cairo_curve_to(cr, -12.0, 10.1, 8.8, 11.6, 16.0, 7.7);
    cairo_curve_to(cr, 15.1, 13.2, 10.6, 15.6, 1.0, 15.9);
    cairo_curve_to(cr, -9.5, 16.0, -14.8, 13.6, -16.0, 7.7);
    outline(cr, 0xe7a6ad);
    cairo_move_to(cr, -14.9, 8.8);
    cairo_curve_to(cr, -8.0, 11.9, 9.7, 11.7, 15.0, 8.8);
    stroke(cr, 0xffdbcd, 0.72);
    for (int i = -3; i <= 3; ++i) {
        double x = i * 3.25;
        double y = 12.8 - x * x * 0.009;
        cairo_move_to(cr, x - 0.7, y);
        cairo_line_to(cr, x + 0.3, y + 0.6);
    }
    stroke(cr, 0xbd7882, 0.43);
    for (int side : {-1, 1}) {
        cairo_move_to(cr, 0, 11.8);
        cairo_curve_to(cr, side * 4.0, 8.9, side * 4.5, 10.4, side * 3.4, 12.8);
        cairo_curve_to(cr, side * 2.4, 13.9, side, 12.6, 0, 11.8);
        outline(cr, 0xe88199, 0.33);
    }
    oval(cr, 0, 11.9, 0.9, 0.8, 0xa86378);
    // Embroidered heart on each end of the ribbon.
    for (double x : {-10.5, 10.5}) {
        cairo_move_to(cr, x, 12.5);
        cairo_curve_to(cr, x - 2, 10.6, x - 2.3, 12.9, x, 13.75);
        cairo_curve_to(cr, x + 2.3, 12.9, x + 2, 10.6, x, 12.5);
        fill(cr, 0xffe0d9);
    }

    cairo_save(cr);
    cairo_translate(cr, 7.0, -5.8 - 0.6 * std::sin(frame * kPi / 8.0));
    for (int i = 0; i < 2; ++i) {
        cairo_move_to(cr, 0, 0);
        cairo_line_to(cr, 2.0, -0.22);
        cairo_line_to(cr, 0.35, 2.0);
        cairo_line_to(cr, 2.5, 1.68);
        stroke(cr, 0x9b8cb7, 0.55);
        cairo_translate(cr, 3.45, -2.7);
        cairo_scale(cr, 1.25, 1.25);
    }
    cairo_restore(cr);
}

} // namespace

void draw_procedural_cat(cairo_t* cr,
                         double cx, double cy,
                         double scale,
                         PetState state,
                         Direction direction,
                         int frame, bool santa_hat, Coat coat, double paw_reach, ActionState::Effect action,
                         ChoirPose choir) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    if (faces_west(direction)) cairo_scale(cr, -scale, scale);
    else                       cairo_scale(cr,  scale, scale);

    if (state == PetState::Sleep) {
        draw_basket_and_curled_cat(cr, frame, santa_hat, coat);
    } else {
        draw_awake_cat(cr, state, frame, santa_hat, coat, paw_reach, action, choir);

        if (state == PetState::Scratch) {
            cairo_set_source_rgba(cr, 0.85, 0.20, 0.20, 0.85);
            cairo_set_line_width(cr, 0.6);
            for (int i = 0; i < 3; ++i) {
                const double y = -1 + i * 1.6;
                // Scratch marks on the wall in front of the cat (+x side).
                cairo_move_to(cr, 13, y);
                cairo_line_to(cr, 16, y);
                cairo_stroke(cr);
            }
        }
    }
    cairo_restore(cr);
}

void CatRenderer::draw(cairo_t* cr, Vec2 position, PetState state, Direction direction,
                       int frame, bool santa_hat, double reach, ActionState::Effect action, ChoirPose choir) {
    if (festive_ != santa_hat) {
        for (auto& image : sleeping_) image.reset();
        for (auto& image : stride_) image.reset();
        pose_.reset();
        festive_ = santa_hat;
    }
    // A stride has eight poses. The sixteen breathing phases share nine
    // heights. For other activities keep just the current animation frame.
    constexpr int heights[] = {4,5,6,7,8,7,6,5,4,3,2,1,0,1,2,3};
    auto& image = state == PetState::Run ? stride_[frame % 8]
                : state == PetState::Sleep ? sleeping_[heights[frame % 16]] : pose_;
    const bool changed = &image == &pose_ && (state != last_state_ || frame != last_frame_ ||
                         reach != last_reach_ || action != last_action_ || choir != last_choir_);
    if (changed) {
        last_state_ = state;
        last_frame_ = frame;
        last_reach_ = reach;
        last_action_ = action;
        last_choir_ = choir;
    }
    const int radius = static_cast<int>(std::ceil(21 * scale_));
    if (!image || changed) {
        const bool reuse = bool(image);
        if (!reuse) image.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 2 * radius, 2 * radius));
        auto* ctx = cairo_create(image.get());
        if (reuse) {
            cairo_set_operator(ctx, CAIRO_OPERATOR_CLEAR);
            cairo_paint(ctx);
            cairo_set_operator(ctx, CAIRO_OPERATOR_OVER);
        }
        draw_procedural_cat(ctx, radius, radius, scale_, state, Direction::E, frame, santa_hat,
                            coat_, reach, action, choir);
        cairo_destroy(ctx);
    }
    cairo_save(cr);
    cairo_translate(cr, std::round(position.x), std::round(position.y));
    if (faces_west(direction)) cairo_scale(cr, -1, 1);
    cairo_set_source_surface(cr, image.get(), -radius, -radius);
    cairo_rectangle(cr, -radius, -radius, 2 * radius, 2 * radius);
    cairo_fill(cr);
    cairo_restore(cr);
}

} // namespace aymm
