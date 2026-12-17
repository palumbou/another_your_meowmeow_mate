#pragma once

#include <chrono>
#include <string_view>

namespace aymm {

inline constexpr std::string_view choir_clip = "christmas-cats.ogg";

// Seated is the closed mouth between syllables. Off restores normal behaviour.
enum class ChoirPose { Off, Seated, Parted, Open, Round };

ChoirPose choir_pose(std::chrono::milliseconds elapsed);

} // namespace aymm
