#include "aymm/PetScene.hpp"
#include "aymm/ProceduralCat.hpp"
#include "Illustration.hpp"

#include <algorithm>
#include <cmath>

namespace aymm {
namespace {

using namespace illustration;

void star(cairo_t* cr, double x, double y, double radius) {
    cairo_new_sub_path(cr);
    for (int i = 0; i < 10; ++i) {
        const double a = (i / 5.0 - 0.5) * kPi;
        const double r = (i % 2 == 0 ? 1.0 : 0.47) * radius;
        cairo_line_to(cr, x + r * std::cos(a), y + r * std::sin(a));
    }
    cairo_close_path(cr);
    outline(cr, 0xffdc83, 1.1);
}

void heart(cairo_t* cr, double x, double y, double size) {
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, size, size);
    cairo_move_to(cr, 0, -0.5);
    cairo_curve_to(cr, -1.6, -2.35, -2.8, -0.35, 0, 1.65);
    cairo_curve_to(cr, 2.8, -0.35, 1.6, -2.35, 0, -0.5);
    fill(cr, 0xe87e98);
    cairo_restore(cr);
}

void branches(cairo_t* cr, double top, double bottom, double span, unsigned green) {
    cairo_move_to(cr, 0, top);
    cairo_curve_to(cr, span * 0.3, top + 5, span * 0.45, bottom - 10, span, bottom - 2);
    cairo_curve_to(cr, span + 1, bottom + 1, span * 0.75, bottom + 1, span * 0.57, bottom - 1);
    cairo_curve_to(cr, span * 0.32, bottom + 4, span * 0.12, bottom + 2, 0, bottom + 1);
    cairo_curve_to(cr, -span * 0.33, bottom + 4, -span * 0.53, bottom + 2, -span * 0.62, bottom);
    cairo_curve_to(cr, -span * 0.93, bottom + 2, -span - 2, bottom, -span, bottom - 2);
    cairo_curve_to(cr, -span * 0.6, bottom - 8, -span * 0.3, top + 5, 0, top);
    outline(cr, green, 1.2);
}

void tree_art(cairo_t* cr, int frame, bool playing, bool focus) {
    const double cycle = (frame % 24) * (2 * kPi / 24);
    cairo_save(cr);
    cairo_rectangle(cr, -3, -23, 6, 14);
    fill(cr, 0x99624e);
    cairo_move_to(cr, -10, -12);
    cairo_line_to(cr, 10, -12);
    cairo_line_to(cr, 7.5, 0);
    cairo_line_to(cr, -7.5, 0);
    cairo_close_path(cr);
    outline(cr, 0xc37969, 1.15);
    branches(cr, -60, -21, 28, 0x457a72);
    branches(cr, -73, -38, 22, 0x589385);
    branches(cr, -82, -54, 15, 0x73ac94);
    star(cr, 0, -83, 7);
    cairo_move_to(cr, -9, -64);
    cairo_curve_to(cr, -4, -60, 6, -57, 14, -58);
    cairo_move_to(cr, -15.5, -46);
    cairo_curve_to(cr, -7, -39, 8, -39, 20, -42);
    cairo_move_to(cr, -20.5, -29);
    cairo_curve_to(cr, -8, -22, 11, -23, 24, -27);
    stroke(cr, 0x416965, 0.9);
    struct Bulb { double x, y; unsigned color; };
    constexpr Bulb bulbs[] = {{-6,-62,0xffdc83},{4,-58,0xffaaa2},{11,-58,0xa9dfe5},
        {-12,-44,0xaadff0},{-2,-41,0xffb7a0},{8,-40,0xffe194},{17,-42,0xebacc8},
        {-16,-27,0xffda83},{-5,-24,0xf5aac5},{9,-24,0xb4e3ec},{21,-26,0xffd686}};
    int index = 0;
    for (const auto& bulb : bulbs) {
        const bool bright = !focus && ((frame / 4 + index++) % 3 == 0);
        if (bright) {
            cairo_set_source_rgba(cr, 1, 0.88, 0.6, 0.17);
            cairo_arc(cr, bulb.x, bulb.y, 4.1, 0, 2 * kPi);
            cairo_fill(cr);
        }
        oval(cr, bulb.x, bulb.y, 1.65, 1.95, bulb.color);
    }
    // The paw hits the bauble close to the leftmost point of its swing.
    cairo_save(cr);
    cairo_translate(cr, -24, -25);
    cairo_rotate(cr, playing ? 0.36 * std::cos(cycle) : 0.0);
    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, 0, 8.5);
    stroke(cr, 0xbd925d, 0.95);
    path_ellipse(cr, 0, 12, 4.4, 4.6);
    outline(cr, 0xde7180, 0.9);
    oval(cr, -1.2, 10.6, 0.9, 0.7, 0xffd2bc);
    cairo_restore(cr);
    cairo_restore(cr);
}

void queen_kirby(cairo_t* cr, int frame, bool festive, bool focus) {
    const double nuzzle = 0.5 + 0.5 * std::sin(frame * kPi / 12);
    cairo_save(cr);
    cairo_translate(cr, 71, -25);
    // Cape, feet and sceptre sit behind the round pink silhouette.
    cairo_move_to(cr, -9, -10);
    cairo_curve_to(cr, -14, 0, -20, 9, -24, 13);
    cairo_curve_to(cr, -16, 20, 12, 21, 21, 13);
    cairo_line_to(cr, 11, -9);
    cairo_close_path(cr);
    outline(cr, 0x976395, 1.25);
    path_ellipse(cr, -11.2, 18, 8.5, 4.1);
    outline(cr, 0xca5473, 1.1);
    path_ellipse(cr, 10, 18, 8.5, 4.1);
    outline(cr, 0xe26980, 1.1);
    cairo_move_to(cr, 16, 6);
    cairo_line_to(cr, 31, -32);
    color(cr, ink);
    cairo_set_line_width(cr, 4.5);
    cairo_stroke_preserve(cr);
    stroke(cr, 0xf3c36f, 2.8);
    star(cr, 31.7, -34, 7.1);
    path_ellipse(cr, 0, 0, 20, 19.3);
    outline(cr, 0xffb8ca, 1.45);
    path_ellipse(cr, -18.3, 2.2, 5.6, 4.2);
    outline(cr, 0xf9a8c0, 1.05);
    path_ellipse(cr, 18.6, -0.2, 5.1, 4.7);
    outline(cr, 0xffbfce, 1.05);
    for (double x : {-5.0, 4.4}) {
        oval(cr, x, -3, 2.55, 5.55, 0x403853);
        oval(cr, x, -0.22, 1.7, 2.0, 0x668ebc);
        oval(cr, x - 0.28, -5.15, 1.2, 1.7, 0xfffaf3);
    }
    oval(cr, -11.3, 3.7, 3.6, 1.55, 0xf389a6);
    oval(cr, 10.4, 3.7, 3.6, 1.55, 0xf389a6);
    cairo_move_to(cr, -2, 4.3);
    cairo_curve_to(cr, -0.7, 6.7, 1.2, 6.6, 2.8, 4.1);
    stroke(cr, ink, 0.92);

    cairo_rotate(cr, -0.12);
    cairo_move_to(cr, -10.6, -17.5);
    cairo_line_to(cr, -13.1, -28);
    cairo_line_to(cr, -6.2, -23.7);
    cairo_line_to(cr, -1.4, -32.9);
    cairo_line_to(cr, 3.4, -24);
    cairo_line_to(cr, 10.4, -29.8);
    cairo_line_to(cr, 8.6, -17.5);
    cairo_curve_to(cr, 5, -15.6, -6.7, -15.3, -10.6, -17.5);
    outline(cr, 0xf4cb79, 1.25);
    oval(cr, -1, -20.0, 2.05, 2.3, 0xbf597d);
    oval(cr, -1.6, -20.9, 0.55, 0.63, 0xffdebc);
    cairo_restore(cr);

    for (int side : {-1, 1}) {
        const double rub = side < 0 ? nuzzle : 1 - nuzzle;
        const double x = 71 + side * (34 - 4.2 * rub);
        cairo_save(cr);
        cairo_translate(cr, x, -19);
        cairo_rotate(cr, side * (-0.08 - 0.12 * rub));
        draw_procedural_cat(cr, 0, 0, 1.60, PetState::Idle,
                            side < 0 ? Direction::E : Direction::W, frame, festive);
        cairo_restore(cr);
        if (!focus) heart(cr, x + side * 4, -45 - 4.5 * rub, 1.1 + 0.35 * rub);
    }
}
} // namespace

bool is_christmas(std::time_t when) {
    std::tm local{};
    if (!::localtime_r(&when, &local)) return false;
    return (local.tm_mon == 10 && local.tm_mday >= 15) ||
            local.tm_mon == 11 || (local.tm_mon == 0 && local.tm_mday <= 6);
}

ChristmasTree ChristmasTree::place(Rect output) {
    const int x = std::clamp(output.w / 2 + 99, 0, std::max(0, output.w - 62));
    const int y = std::clamp(output.h / 2 + 45, std::min(195, output.h), output.h);
    return {output.x + x, output.y + y};
}

std::array<Rect, 6> ChristmasTree::hit_areas() const {
    return {{{x - 13, y - 193, 26, 42}, {x - 27, y - 151, 54, 45},
             {x - 43, y - 106, 86, 40}, {x - 61, y - 66, 122, 34},
             {x - 20, y - 32, 40, 33}, {x - 70, y - 42, 30, 25}}};
}

double tree_paw_reach(int frame) {
    const double bow = (1 + std::cos((frame % 24) * (2 * kPi / 24))) * 0.5;
    return bow * bow * bow;
}

void draw_christmas_tree(cairo_t* cr, ChristmasTree tree, int frame, bool playing, bool focus) {
    cairo_save(cr);
    cairo_translate(cr, tree.x, tree.y);
    cairo_scale(cr, 2.12, 2.12);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    tree_art(cr, frame, playing, focus);
    cairo_restore(cr);
}

void TreeRenderer::Release::operator()(cairo_surface_t* surface) const {
    cairo_surface_destroy(surface);
}

void TreeRenderer::draw(cairo_t* cr, ChristmasTree tree, int frame, bool playing, bool focus) {
    // The lights change every four frames. Only the swinging bauble needs
    // all 24 phases. Keep one raster while the cats move around the tree.
    const int phase = focus ? 27 : playing ? frame % 24 : 24 + (frame / 4) % 3;
    constexpr int width = 158, height = 204, base = 198;
    if (phase != phase_) {
        image_.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height));
        auto* ctx = cairo_create(image_.get());
        draw_christmas_tree(ctx, {width / 2, base}, frame, playing, focus);
        cairo_destroy(ctx);
        phase_ = phase;
    }
    const int left = tree.x - width / 2;
    const int top = tree.y - base;
    cairo_set_source_surface(cr, image_.get(), left, top);
    cairo_rectangle(cr, left, top, width, height);
    cairo_fill(cr);
}

void draw_queen(cairo_t* cr, int frame, bool festive, bool focus) {
    cairo_save(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    queen_kirby(cr, frame, festive, focus);
    cairo_restore(cr);
}

} // namespace aymm
