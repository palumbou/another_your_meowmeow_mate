#pragma once

#include <cairo/cairo.h>
#include <numbers>

namespace aymm::illustration {

inline constexpr double kPi = std::numbers::pi;

inline void path_ellipse(cairo_t* cr, double cx, double cy, double rx, double ry) {
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0, 0, 1, 0, 2 * kPi);
    cairo_restore(cr);
}

inline constexpr unsigned ink   = 0x554958;
inline constexpr unsigned pink  = 0xefaaa8;

inline void color(cairo_t* cr, unsigned rgb) {
    cairo_set_source_rgb(cr, ((rgb >> 16) & 255) / 255.0,
                            ((rgb >> 8) & 255) / 255.0, (rgb & 255) / 255.0);
}

inline void fill(cairo_t* cr, unsigned rgb) {
    color(cr, rgb);
    cairo_fill(cr);
}

inline void outline(cairo_t* cr, unsigned rgb, double width = 0.53) {
    color(cr, rgb);
    cairo_fill_preserve(cr);
    color(cr, ink);
    cairo_set_line_width(cr, width);
    cairo_stroke(cr);
}

inline void oval(cairo_t* cr, double x, double y, double rx, double ry, unsigned rgb) {
    path_ellipse(cr, x, y, rx, ry);
    fill(cr, rgb);
}

inline void stroke(cairo_t* cr, unsigned rgb, double width) {
    color(cr, rgb);
    cairo_set_line_width(cr, width);
    cairo_stroke(cr);
}

} // namespace aymm::illustration
