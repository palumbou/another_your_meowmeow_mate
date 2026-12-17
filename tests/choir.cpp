#include "aymm/ProceduralCat.hpp"

#include <chrono>
#include <cstdio>
#include <vector>

namespace {
using namespace aymm;

// Keep the animation frame fixed so that only the mouth can invalidate the pose.
bool check_mouth(Coat coat, double scale, Direction direction) {
    CatRenderer cat(scale, coat);
    auto* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 180, 180);
    auto* cr = cairo_create(surface);
    auto render = [&](ChoirPose pose) {
        cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
        if (pose == ChoirPose::Off)
            cat.draw(cr, {90, 90}, PetState::Idle, direction, 0, true);
        else
            cat.sing(cr, {90, 90}, direction, 0, true, pose);
        cairo_surface_flush(surface);
        const auto* data = cairo_image_surface_get_data(surface);
        return std::vector<unsigned char>(data, data + 180 * cairo_image_surface_get_stride(surface));
    };
    const auto idle = render(ChoirPose::Off);
    const auto seated = render(ChoirPose::Seated);
    const auto parted = render(ChoirPose::Parted);
    const auto open = render(ChoirPose::Open);
    const auto round = render(ChoirPose::Round);
    const auto restored = render(ChoirPose::Off);
    const bool ok = cairo_status(cr) == CAIRO_STATUS_SUCCESS && idle == seated && idle == restored
                 && seated != parted && parted != open && open != round && round != seated;
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return ok;
}
} // namespace

int main() {
    using namespace std::chrono_literals;
    using namespace aymm;
    if (choir_pose(0ms) != ChoirPose::Seated || choir_pose(221ms) != ChoirPose::Parted ||
        choir_pose(351ms) != ChoirPose::Open || choir_pose(628ms) != ChoirPose::Round ||
        choir_pose(820ms) != ChoirPose::Seated || choir_pose(20400ms) != ChoirPose::Open ||
        choir_pose(21200ms) != ChoirPose::Open || choir_pose(22000ms) != ChoirPose::Seated ||
        choir_pose(22111ms) != ChoirPose::Off) return 1;

    // At 30 Hz even the quickest pairs of meows must have separate openings.
    int openings = 0;
    auto last = ChoirPose::Off;
    for (int i = 0; i < 665; ++i) {
        const auto pose = choir_pose(i * 1000ms / 30);
        if (pose == ChoirPose::Open && pose != last) ++openings;
        last = pose;
    }
    if (openings != 67 || last != ChoirPose::Off) {
        std::fprintf(stderr, "Expected 67 meows, got %d\n", openings);
        return 1;
    }
    if (!check_mouth(coats.front(), 4.0, Direction::E) ||
        !check_mouth(coats.back(), 3.1, Direction::W)) return 1;
}
