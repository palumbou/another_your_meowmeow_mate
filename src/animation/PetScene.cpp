#include "aymm/PetScene.hpp"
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

constexpr double scale = 2.12;
constexpr int play_offset = 116;
constexpr int paw_height = 43;

struct Ornament {
    double x, y, length, radius, phase;
    unsigned color, shade;
    std::optional<TreeSide> target = {};
};

constexpr Ornament ornaments[] = {
    {-14.6, -56, 9.0, 3.2, 0.8, 0xf3b84e, 0xd98036},
    { 14.6, -56, 9.0, 3.2, 3.4, 0xec7889, 0xc3465d},
    {-21.6, -40, 9.6, 3.7, 4.2, 0x86dced, 0x4d95bd},
    { 21.6, -40, 9.6, 3.7, 1.5, 0xf3b84e, 0xd98036},
    {-27.5, -23, 11.5, 4.4, 0.0, 0xec7889, 0xc3465d, TreeSide::Left},
    { 27.5, -23, 11.5, 4.4, 3.1, 0x86dced, 0x4d95bd, TreeSide::Right},
};

void bauble(cairo_t* cr, const Ornament& ball, double angle) {
    cairo_save(cr);
    cairo_translate(cr, ball.x, ball.y);
    cairo_rotate(cr, angle);
    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, 0, ball.length);
    stroke(cr, 0xf6d692, 0.78);
    cairo_translate(cr, 0, ball.length);
    const double r = ball.radius;
    cairo_rectangle(cr, -1.35, -r - 1.1, 2.7, 1.9);
    outline(cr, 0xffdc83, 0.45);
    path_ellipse(cr, 0, 0, r, r);
    outline(cr, ball.shade, 0.72);
    oval(cr, -0.10 * r, -0.16 * r, 0.86 * r, 0.79 * r, ball.color);
    oval(cr, -0.36 * r, -0.42 * r, 0.24 * r, 0.20 * r, 0xfff5dc);
    oval(cr, 0.44 * r, 0.32 * r, 0.11 * r, 0.11 * r, 0xfff5dc);
    cairo_restore(cr);
}

void tree_art(cairo_t* cr, int frame, std::optional<TreeSide> playing, bool focus) {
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
        {-12,-44,0xaadff0},{-2,-41,0xffb7a0},{8,-40,0xffe194},{15,-42,0xebacc8},
        {-16,-27,0xffda83},{-5,-24,0xf5aac5},{9,-24,0xb4e3ec},{16,-26,0xffd686}};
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
    // A hit pushes the selected lower ornament inwards. Its extra swing
    // dies away before the paw reaches out again at the next cycle.
    const double impulse = 0.64 * std::sin(2 * cycle) * std::exp(-0.36 * cycle);
    for (const auto& ball : ornaments) {
        double angle = 0.16 * std::sin(cycle + ball.phase);
        if (playing && ball.target == playing)
            angle += playing == TreeSide::Left ? -impulse : impulse;
        bauble(cr, ball, focus ? 0 : angle);
    }
    cairo_restore(cr);
}

} // namespace

bool is_christmas(std::time_t when) {
    std::tm local{};
    if (!::localtime_r(&when, &local)) return false;
    return (local.tm_mon == 10 && local.tm_mday >= 15) ||
            local.tm_mon == 11 || (local.tm_mon == 0 && local.tm_mday <= 6);
}

ChristmasTree ChristmasTree::place(Rect output) {
    ChristmasTree tree{};
    tree.move_to(output, output.x + output.w / 2, output.y + output.h - 26);
    return tree;
}

void ChristmasTree::move_to(Rect screen, double base_x, double base_y) {
    output = screen;
    // Keep the star, swinging ornaments and the cat's basket on screen.
    const int pad = std::min(86, screen.w / 2);
    const int top = std::min(195, screen.h);
    x = screen.x + std::clamp(int(std::lround(base_x)) - screen.x, pad, screen.w - pad);
    y = screen.y + std::clamp(int(std::lround(base_y)) - screen.y, top, std::max(top, screen.h - 26));
}

bool ChristmasTree::contains(double gx, double gy) const {
    for (const auto& area : hit_areas())
        if (area.contains(gx, gy)) return true;
    return false;
}

bool ChristmasTree::has_room(TreeSide side) const {
    const double cx = play_spot(side).x;
    return cx >= output.x + 68 && cx <= output.x + output.w - 68;
}

Vec2 ChristmasTree::play_spot(TreeSide side) const {
    return {x + (side == TreeSide::Left ? -1.0 : 1.0) * play_offset, double(y - paw_height)};
}

std::array<Rect, 11> ChristmasTree::hit_areas() const {
    std::array<Rect, 11> areas{{
        {x - 13, y - 193, 26, 42}, {x - 27, y - 151, 54, 45},
        {x - 43, y - 106, 86, 40}, {x - 61, y - 66, 122, 34},
        {x - 20, y - 32, 40, 33}
    }};
    // Cover the swept arcs without changing the Wayland input region per frame.
    constexpr size_t canopy_and_pot = 5;
    static_assert(canopy_and_pot + std::size(ornaments) == areas.size());
    static_assert(areas.size() + 1 == OverlaySurface::InputRegions{}.size());
    size_t i = canopy_and_pot;
    for (const auto& ball : ornaments) {
        const int half = ball.target ? 26 : 13;
        const int cx = x + std::lround(scale * ball.x);
        const int cy = y + std::lround(scale * (ball.y + ball.length));
        areas[i++] = {cx - half, cy - 15, 2 * half, 26};
    }
    return areas;
}

double tree_paw_reach(int frame) {
    const double bow = (1 + std::cos((frame % 24) * (2 * kPi / 24))) * 0.5;
    return bow * bow * bow;
}

void draw_christmas_tree(cairo_t* cr, ChristmasTree tree, int frame,
                         std::optional<TreeSide> playing, bool focus) {
    cairo_save(cr);
    cairo_translate(cr, tree.x, tree.y);
    cairo_scale(cr, scale, scale);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    tree_art(cr, frame, playing, focus);
    cairo_restore(cr);
}

void TreeRenderer::Release::operator()(cairo_surface_t* surface) const {
    cairo_surface_destroy(surface);
}

void TreeRenderer::draw(cairo_t* cr, ChristmasTree tree, int frame,
                        std::optional<TreeSide> playing, bool focus) {
    // All six pendulums share one 24-frame cycle and a single cached raster.
    const int phase = focus ? 24 : frame % 24;
    if (focus) playing.reset();
    constexpr int width = 176, height = 204, base = 198;
    if (phase != phase_ || playing != playing_) {
        if (!image_) image_.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height));
        auto* ctx = cairo_create(image_.get());
        cairo_set_operator(ctx, CAIRO_OPERATOR_CLEAR);
        cairo_paint(ctx);
        cairo_set_operator(ctx, CAIRO_OPERATOR_OVER);
        draw_christmas_tree(ctx, {width / 2, base}, frame, playing, focus);
        cairo_destroy(ctx);
        phase_ = phase;
        playing_ = playing;
    }
    const int left = tree.x - width / 2;
    const int top = tree.y - base;
    cairo_set_source_surface(cr, image_.get(), left, top);
    cairo_rectangle(cr, left, top, width, height);
    cairo_fill(cr);
}

} // namespace aymm
