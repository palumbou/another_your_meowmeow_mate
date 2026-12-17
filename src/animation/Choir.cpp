#include "aymm/Choir.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>

namespace aymm {

ChoirPose choir_pose(std::chrono::milliseconds elapsed) {
    // Lead meows from the arrangement of christmas-cats.ogg, in milliseconds.
    // Follow the recording's rubato and final chord without decoding audio at runtime.
    struct Note { std::uint16_t start, length; };
    static constexpr Note notes[] = {
        {25, 756},
        {890, 384},   {1319, 191},  {1519, 193},  {1701, 374},
        {2104, 376},  {2532, 193},  {2722, 192},  {2898, 369},
        {3295, 382},  {3722, 184},  {3909, 189},  {4071, 365},
        {4458, 382},  {4878, 186},  {5075, 188},  {5233, 371},
        {5623, 387},  {6072, 197},  {6278, 198},  {6432, 394},
        {6836, 380},  {7281, 184},  {7470, 196},  {7637, 381},
        {8039, 379},  {8455, 180},  {8650, 193},  {8823, 374},
        {9211, 381},  {9628, 181},  {9826, 191},  {9984, 361},
        {10370, 372}, {10799, 182}, {10986, 189}, {11155, 356},
        {11523, 364}, {11942, 180}, {12140, 187}, {12301, 357},
        {12684, 383}, {13106, 183}, {13288, 188}, {13452, 359},
        {13838, 384}, {14252, 183}, {14448, 189}, {14613, 368},
        {15001, 365}, {15433, 184}, {15624, 184}, {15772, 371},
        {16163, 377}, {16577, 183}, {16787, 192}, {16933, 379},
        {17334, 393}, {17758, 192}, {17966, 195}, {18129, 380},
        {18508, 446}, {19029, 215}, {19248, 230}, {19448, 438},
        {19934, 988}, {20922, 569},
    };
    const auto ms = elapsed.count();
    if (ms >= 22111) return ChoirPose::Off;
    const auto next = std::upper_bound(std::begin(notes), std::end(notes), ms,
        [](auto time, Note note) { return time < note.start; });
    if (next == std::begin(notes)) return ChoirPose::Seated;
    const auto note = *std::prev(next);
    // Closed "m", narrow "i", open "a", rounded "o", then a breath.
    const auto percent = 100 * (ms - note.start) / note.length;
    if (percent < 19 || percent >= 94) return ChoirPose::Seated;
    if (percent < 34) return ChoirPose::Parted;
    if (percent < 68) return ChoirPose::Open;
    return ChoirPose::Round;
}

} // namespace aymm
