#pragma once

#include "aymm/CursorProvider.hpp"
#include <memory>

namespace aymm {

// The provider owns a per-process, non-persistent KWin script.
std::unique_ptr<CursorProvider> make_kwin_cursor(int hz);

} // namespace aymm
