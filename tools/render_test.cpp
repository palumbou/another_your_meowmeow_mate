// cmake --build build --target render_test
// build/render_test cat.png                 # cat and speech bubbles
// build/render_test --poses cat-poses.png   # native-size artwork on two backgrounds
// build/render_test --scenes scenes.png     # ordinary and festive scenes
#include "aymm/ProceduralCat.hpp"
#include "aymm/PetScene.hpp"
#include "aymm/SpeechBubble.hpp"
#include <cairo/cairo.h>
#include <cstdio>
#include <string_view>

namespace {
int save_png(cairo_surface_t* surface, cairo_t* cr, const char* path) {
    auto status = cairo_status(cr);
    if (status == CAIRO_STATUS_SUCCESS) status = cairo_surface_write_to_png(surface, path);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if (status != CAIRO_STATUS_SUCCESS) std::fprintf(stderr, "%s\n", cairo_status_to_string(status));
    return status == CAIRO_STATUS_SUCCESS ? 0 : 1;
}

int scene_sheet(const char* path) {
    using namespace aymm;
    constexpr int width = 306, height = 256;
    auto* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 3 * width, height);
    auto* cr = cairo_create(surface);
    const char* labels[] = {"Gatto bianco", "Natale · sinistra", "Natale · destra"};
    for (int i = 0; i < 3; ++i) {
        const bool christmas = i != 0;
        cairo_save(cr);
        cairo_translate(cr, i * width, 0);
        if (christmas) cairo_set_source_rgb(cr, 0.13, 0.21, 0.24);
        else cairo_set_source_rgb(cr, 0.95, 0.93, 0.90);
        cairo_rectangle(cr, 0, 0, width, height);
        cairo_fill(cr);
        const auto side = i == 2 ? TreeSide::Right : TreeSide::Left;
        const ChristmasTree tree{width / 2 + (i == 2 ? -55 : 55), 210};
        const auto spot = christmas ? tree.play_spot(side) : Vec2{width / 2.0, 167};
        if (christmas) draw_christmas_tree(cr, tree, 0, side, false);
        draw_procedural_cat(cr, spot.x, spot.y, 4, PetState::Idle, i == 2 ? Direction::W : Direction::E,
                            0, christmas, coats[0], christmas ? tree_paw_reach(0) : -1);
        if (christmas) cairo_set_source_rgb(cr, 0.92, 0.94, 0.89);
        else cairo_set_source_rgb(cr, 0.32, 0.27, 0.31);
        cairo_set_font_size(cr, 13);
        cairo_text_extents_t extents;
        cairo_text_extents(cr, labels[i], &extents);
        cairo_move_to(cr, (width - extents.width) / 2 - extents.x_bearing, 240);
        cairo_show_text(cr, labels[i]);
        cairo_restore(cr);
    }
    return save_png(surface, cr, path);
}

int walk_sheet(const char* path) {
    using namespace aymm;
    constexpr int width = 186, height = 156;
    auto* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 8 * width, 2 * height);
    auto* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 0.95, 0.93, 0.90);
    cairo_paint(cr);
    cairo_set_source_rgb(cr, 0.15, 0.18, 0.24);
    cairo_rectangle(cr, 0, height, 8 * width, height);
    cairo_fill(cr);
    for (int i = 0; i < 8; ++i) {
        const double x = (i + 0.5) * width;
        draw_procedural_cat(cr, x, 80, 4, PetState::Run, Direction::E, i);
        draw_procedural_cat(cr, x, 80 + height, 4, PetState::Run, Direction::W, i, false, coats.back());
    }
    return save_png(surface, cr, path);
}

int pose_sheet(const char* path) {
    using namespace aymm;
    constexpr int width = 704, row_height = 178;
    auto* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, row_height * 2);
    auto* cr = cairo_create(surface);
    struct Pose { PetState state; Direction direction; int frame; const char* label; };
    const Pose poses[] = {
        {PetState::Idle, Direction::E, 2, "Fermo"},
        {PetState::Run, Direction::E, 2, "Corsa"},
        {PetState::Run, Direction::W, 6, "Cambio di verso"},
        {PetState::Sleep, Direction::None, 4, "Nella cuccia"},
    };
    for (int row = 0; row < 2; ++row) {
        double y = row * row_height;
        if (row == 0) cairo_set_source_rgb(cr, 0.96, 0.94, 0.90);
        else cairo_set_source_rgb(cr, 0.13, 0.16, 0.21);
        cairo_rectangle(cr, 0, y, width, row_height);
        cairo_fill(cr);
        for (int i = 0; i < 4; ++i) {
            double x = (i + 0.5) * width / 4.0;
            const auto& pose = poses[i];
            draw_procedural_cat(cr, x, y + 80, 4, pose.state, pose.direction, pose.frame);
            if (row == 0) cairo_set_source_rgb(cr, 0.31, 0.28, 0.32);
            else cairo_set_source_rgb(cr, 0.85, 0.87, 0.90);
            cairo_set_font_size(cr, 12);
            cairo_text_extents_t extents;
            cairo_text_extents(cr, pose.label, &extents);
            cairo_move_to(cr, x - extents.width / 2 - extents.x_bearing, y + 166);
            cairo_show_text(cr, pose.label);
        }
    }
    return save_png(surface, cr, path);
}
} // namespace

int main(int argc, char** argv) {
    using namespace aymm;
    if (argc == 3 && std::string_view(argv[1]) == "--poses") return pose_sheet(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--scenes") return scene_sheet(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--walk") return walk_sheet(argv[2]);
    const int W = 520, H = 150;
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t* cr = cairo_create(surf);

    cairo_set_source_rgba(cr, 0.10, 0.10, 0.15, 1.0);
    cairo_paint(cr);

    struct Pose { PetState s; Direction d; const char* label; const char* speech; };
    Pose poses[] = {
        { PetState::Idle,    Direction::E,    "idle",    "Hi!"           },
        { PetState::Run,     Direction::E,    "run-E",   nullptr         },
        { PetState::Run,     Direction::W,    "run-W",   nullptr         },
        { PetState::Sleep,   Direction::None, "sleep",   nullptr         },
        { PetState::Wake,    Direction::E,    "wake",    "Break time!"   },
    };

    SpeechBubble bubble;
    for (int i = 0; i < 5; ++i) {
        const double cx = 70 + i * 96.0;
        const double cy = 90.0;
        draw_procedural_cat(cr, cx, cy, 2.6, poses[i].s, poses[i].d, i);

        if (poses[i].speech) {
            bubble.say(poses[i].speech, std::chrono::seconds(60));
            bubble.draw(cr, cx, cy - 30);
        }

        cairo_set_source_rgba(cr, 0.85, 0.85, 0.85, 1.0);
        cairo_set_font_size(cr, 10);
        cairo_move_to(cr, cx - 20, cy + 60);
        cairo_show_text(cr, poses[i].label);
    }

    const char* path = (argc > 1) ? argv[1] : "cat.png";
    return save_png(surf, cr, path);
}
