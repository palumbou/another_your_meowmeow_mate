#pragma once

#include "aymm/Config.hpp"
#include "aymm/CursorProvider.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

typedef struct _cairo cairo_t;

namespace aymm {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool operator==(const Rect&) const = default;
    bool contains(double px, double py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

// Layer-shell surfaces or GNOME Shell actors. The caller supplies
// a draw callback that paints onto a Cairo context covering each output. The
// pet position is expressed in compositor-global coordinates; per-output
// surfaces apply the right translation before invoking the draw callback so
// the user code only ever talks in global coords.
//
// `monitor=auto` (Config) creates one surface per detected wl_output. Any
// other value filters by wl_output name (e.g. "DP-1").
class OverlaySurface {
public:
    // Paint each independently moving item in global coordinates. Each item
    // contributes its own damage rectangle, even on a large desktop.
    using Paint = std::function<void(const std::function<void(cairo_t*)>&)>;
    using DrawFn = std::function<void(const Paint&, Rect)>;

    OverlaySurface();
    ~OverlaySurface();

    OverlaySurface(const OverlaySurface&)            = delete;
    OverlaySurface& operator=(const OverlaySurface&) = delete;

    bool connect(const Config& cfg, std::string& err);

    void set_draw(DrawFn fn) { draw_ = std::move(fn); }
    const DrawFn& draw_callback() const { return draw_; }

    enum class PointerEvent { Press, Motion, Release, Cancel };
    // Linux button codes and compositor-global coordinates. Motion and
    // cancellation do not carry a button code.
    using PointerFn = std::function<void(PointerEvent, uint32_t, double, double)>;
    void set_pointer_callback(PointerFn fn) { pointer_cb_ = std::move(fn); }
    const PointerFn& pointer_callback() const { return pointer_cb_; }

    std::optional<CursorPos> cursor_position() const;
    const char* cursor_backend() const;
    void set_tracking(bool enabled);
    void quit() { should_quit_ = true; }
    bool should_quit() const { return should_quit_; }

    bool uses_gnome() const;
    int  display_fd() const;
    bool dispatch_pending();
    void schedule_redraw();

    // Cat and tree hit areas in compositor-global coordinates.
    using InputRegions = std::array<Rect, 12>;
    void set_input_regions(const InputRegions& regions);
    Rect output_at(double x, double y) const;

    // Bounding box of all bound outputs in compositor coordinates. Useful for
    // picking an initial pet position. Returns {0,0,0,0} until at least one
    // output has been configured.
    Rect compositor_bounds() const;

    // Rectangle of the first configured output (a reasonable "primary"
    // hint for cold-start positioning).
    Rect primary_output_rect() const;

    // Internal — exposed so the .cpp's free Wayland callbacks can reach state.
    struct OutputSurface;
    struct Impl;
    Impl* __impl_for_callbacks();

private:
    std::unique_ptr<Impl> impl_;
    DrawFn   draw_;
    PointerFn pointer_cb_;
    bool should_quit_ = false;
};

} // namespace aymm
