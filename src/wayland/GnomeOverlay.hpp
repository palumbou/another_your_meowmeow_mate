#pragma once

#include "aymm/OverlaySurface.hpp"
#include <gio/gio.h>
#include <vector>

namespace aymm {

// GNOME Shell owns the actors. The daemon owns all drawing and pet logic.
class GnomeOverlay {
public:
    GnomeOverlay(OverlaySurface& owner, const OverlaySurface::InputRegions& regions)
        : owner_(owner), regions_(regions) {}
    ~GnomeOverlay();
    bool connect(const Config&, std::string& err);
    void redraw();
    void set_tracking(bool enabled);
    const auto& monitors() const { return monitors_; }
    auto cursor() const { return cursor_; }

private:
    OverlaySurface& owner_;
    const OverlaySurface::InputRegions& regions_;
    std::vector<Rect> monitors_;
    std::optional<CursorPos> cursor_;
    GDBusProxy* proxy_ = nullptr;
    std::string monitor_;
    int hz_ = 0;
    bool pending_ = false, dirty_ = false;
    bool layout(GVariant* args);
    void signal(const char* name, GVariant* args);
    void send(const char* method, GVariant* args);
};

} // namespace aymm
