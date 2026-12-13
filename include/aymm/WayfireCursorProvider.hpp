#pragma once

#include "aymm/CursorProvider.hpp"
#include <memory>

namespace aymm {

std::unique_ptr<CursorProvider> make_wayfire_cursor();

} // namespace aymm
