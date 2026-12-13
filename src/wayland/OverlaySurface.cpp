#include "aymm/OverlaySurface.hpp"
#include "GnomeOverlay.hpp"
#ifdef AYMM_CURSOR_SESSION
#include "ext-image-copy-capture-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#endif

#include <algorithm>
#include <array>
#include <climits>
#include <cairo/cairo.h>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/memfd.h>
#include <memory>
#include <poll.h>
#include <string>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>

#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include "xdg-output-unstable-v1-client-protocol.h"

namespace aymm {

namespace {

int memfd_create_compat(const char* name, unsigned flags) {
#ifdef __NR_memfd_create
    return static_cast<int>(::syscall(__NR_memfd_create, name, flags));
#else
    (void)flags;
    char tmpl[] = "/tmp/aymm-XXXXXX";
    int fd = ::mkstemp(tmpl);
    if (fd >= 0) ::unlink(tmpl);
    return fd;
#endif
}

uint32_t layer_to_proto(OverlayLayer l) {
    switch (l) {
        case OverlayLayer::Background: return ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND;
        case OverlayLayer::Bottom:     return ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM;
        case OverlayLayer::Top:        return ZWLR_LAYER_SHELL_V1_LAYER_TOP;
        case OverlayLayer::Overlay:    return ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
    }
    return ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
}

} // namespace

// A fresh memfd is already transparent. Only pages covered by the artwork
// need to be written. Keep the previous ink extent separately for each buffer.
struct ShmFrame {
    wl_buffer* buffer = nullptr;
    void* data = MAP_FAILED;
    size_t bytes = 0;
    int width = 0, height = 0;
    bool busy = false;
    unsigned moves = 0;
    std::vector<Rect> ink;
    OverlaySurface::OutputSurface* owner = nullptr;

    // Only discard storage after the compositor has released this buffer.
    // If hole punching is unavailable, retain the ink for the next clear.
    void discard() {
        if (busy) return;
        if (::madvise(data, bytes, MADV_REMOVE) == 0) ink.clear();
        moves = 0;
    }

    ~ShmFrame() {
        if (buffer) wl_buffer_destroy(buffer);
        if (data != MAP_FAILED) ::munmap(data, bytes);
    }
};

struct OverlaySurface::OutputSurface {
    OverlaySurface* parent = nullptr;
    wl_output*      output = nullptr;
    zxdg_output_v1* logical_output = nullptr;
    bool            have_logical_position = false;
    uint32_t        global_name = 0;
    std::string     name;

    int             origin_x = 0;
    int             origin_y = 0;
    int             phys_w   = 0;
    int             phys_h   = 0;
    bool            geom_done = false;
#ifdef AYMM_CURSOR_SESSION
    bool rotated = false;
    ext_image_copy_capture_cursor_session_v1* cursor = nullptr;
    std::optional<CursorPos> pixel;
    void drop_cursor() {
        if (cursor) ext_image_copy_capture_cursor_session_v1_destroy(cursor);
        cursor = nullptr;
        pixel.reset();
    }
#endif

    wl_surface*              surface       = nullptr;
    zwlr_layer_surface_v1*   layer_surface = nullptr;
    wl_callback*             frame_cb      = nullptr;

    int  width  = 0;
    int  height = 0;
    bool configured = false;
    bool surface_built = false;

    std::array<std::unique_ptr<ShmFrame>, 2> frames;
    std::vector<Rect> presented_ink;
    bool redraw_pending = true;

    // Pointer state: which surface currently has the pointer, and its local
    // position within that surface (in compositor pixels relative to origin).
    bool   pointer_inside = false;
    double pointer_x = 0;
    double pointer_y = 0;

    // Last input region we committed, so we can skip redundant updates.
    OverlaySurface::InputRegions last_regions{};

    void close_layer() {
        configured = false;
        if (frame_cb) wl_callback_destroy(frame_cb);
        if (layer_surface) zwlr_layer_surface_v1_destroy(layer_surface);
        if (surface) wl_surface_destroy(surface);
        frame_cb = nullptr;
        layer_surface = nullptr;
        surface = nullptr;
        for (auto& frame : frames) frame.reset();
    }

    ~OutputSurface() {
        close_layer();
#ifdef AYMM_CURSOR_SESSION
        drop_cursor();
#endif
        if (logical_output) zxdg_output_v1_destroy(logical_output);
        if (output) {
            if (wl_output_get_version(output) >= WL_OUTPUT_RELEASE_SINCE_VERSION)
                wl_output_release(output);
            else
                wl_output_destroy(output);
        }
    }
};

struct OverlaySurface::Impl {
    wl_display*              display     = nullptr;
    wl_compositor*           compositor  = nullptr;
    wl_shm*                  shm         = nullptr;
    zwlr_layer_shell_v1*     layer_shell = nullptr;
    zxdg_output_manager_v1*  output_manager = nullptr;
    wl_seat*                 seat        = nullptr;
    uint32_t                 seat_name   = 0;
    wl_pointer*              pointer     = nullptr;

    std::vector<std::unique_ptr<OutputSurface>> outputs;
    InputRegions regions{};
    std::unique_ptr<GnomeOverlay> gnome;
    bool tracking = false;
#ifdef AYMM_CURSOR_SESSION
    ext_image_copy_capture_manager_v1* capture = nullptr;
    ext_output_image_capture_source_manager_v1* sources = nullptr;
#endif
    bool ready = false;
    OverlayLayer  layer = OverlayLayer::Overlay;
    std::string   monitor_request = "auto";

    // Pointer focus: which OutputSurface the pointer entered last.
    OutputSurface* pointer_focus = nullptr;

    void clear_pointer_focus() {
        if (!pointer_focus) return;
        pointer_focus = nullptr;
        const auto& cb = parent->pointer_callback();
        if (cb) cb(PointerEvent::Cancel, 0, 0, 0);
    }

    OverlaySurface* parent = nullptr;
};

namespace {

// Forward declarations.
void render_output_with(OverlaySurface::OutputSurface* o, OverlaySurface::Impl* impl);
void build_surface_for(OverlaySurface::OutputSurface* o, OverlaySurface::Impl* impl);

// Trampoline so the frame/configure callbacks (which only have an
// OutputSurface*) can reach the parent's private Impl.
struct ImplAccess {
    static OverlaySurface::Impl* impl_of(OverlaySurface* p) {
        return p->__impl_for_callbacks();
    }
};

// ---- wl_output listener -----------------------------------------------------

void set_output_origin(OverlaySurface::OutputSurface* o, int x, int y) {
    if (o->origin_x == x && o->origin_y == y) return;
    o->origin_x = x;
    o->origin_y = y;
    if (o->configured) {
        auto* impl = ImplAccess::impl_of(o->parent);
        o->parent->set_input_regions(impl->regions);
        o->redraw_pending = true;
        render_output_with(o, impl);
    }
}

void output_geometry(void* data, wl_output*, int32_t x, int32_t y,
                     int32_t /*pw*/, int32_t /*ph*/, int32_t /*subpixel*/,
                     const char*, const char*, int32_t transform) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
#ifdef AYMM_CURSOR_SESSION
    o->rotated = (transform & 1) != 0;
#endif
    // Some compositors send (0, 0) for every wl_output. The cursor and
    // layer surfaces use the logical coordinates supplied by xdg-output.
    if (!o->have_logical_position) set_output_origin(o, x, y);
}
void output_mode(void* data, wl_output*, uint32_t flags,
                 int32_t w, int32_t h, int32_t) {
    if (!(flags & WL_OUTPUT_MODE_CURRENT)) return;
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    o->phys_w = w;
    o->phys_h = h;
}
void output_done(void* data, wl_output*) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    o->geom_done = true;
    auto* impl = ImplAccess::impl_of(o->parent);
    if (impl->ready && (impl->monitor_request == "auto" || impl->monitor_request == o->name))
        build_surface_for(o, impl);
}
void output_scale(void*, wl_output*, int32_t) {}
void output_name(void* data, wl_output*, const char* name) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    if (name) o->name = name;
}
void output_description(void*, wl_output*, const char*) {}

const wl_output_listener kOutputListener = {
    output_geometry, output_mode, output_done, output_scale,
    output_name, output_description,
};

const zxdg_output_v1_listener kLogicalOutputListener = {
    [](void* data, zxdg_output_v1*, int32_t x, int32_t y) {
        auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
        o->have_logical_position = true;
        set_output_origin(o, x, y);
    },
    [](void*, zxdg_output_v1*, int32_t, int32_t) {}, // layer configure gives us the surface size
    [](void*, zxdg_output_v1*) {},
    [](void* data, zxdg_output_v1*, const char* name) { output_name(data, nullptr, name); },
    [](void*, zxdg_output_v1*, const char*) {},
};

void bind_logical_output(OverlaySurface::OutputSurface* o, zxdg_output_manager_v1* manager) {
    if (!manager || o->logical_output) return;
    o->logical_output = zxdg_output_manager_v1_get_xdg_output(manager, o->output);
    zxdg_output_v1_add_listener(o->logical_output, &kLogicalOutputListener, o);
}

// ---- buffer + render --------------------------------------------------------

void buffer_release(void* data, wl_buffer*) {
    auto* frame = static_cast<ShmFrame*>(data);
    frame->busy = false;
    auto* o = frame->owner;
    if (o->presented_ink.empty() && !frame->ink.empty()) frame->discard();
    render_output_with(o, ImplAccess::impl_of(o->parent));
}
const wl_buffer_listener kBufferListener = { buffer_release };

std::unique_ptr<ShmFrame> make_frame(OverlaySurface::OutputSurface* o, wl_shm* shm) {
    const int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, o->width);
    if (stride <= 0 || o->height <= 0 || o->height > INT32_MAX / stride) return {};
    const int size = stride * o->height;
    const int fd = memfd_create_compat("aymm-buf", MFD_CLOEXEC);
    if (fd < 0) return {};
    auto frame = std::make_unique<ShmFrame>();
    if (::ftruncate(fd, size) == 0) {
        frame->data = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    }
    if (frame->data != MAP_FAILED) {
        frame->bytes = size;
        auto* pool = wl_shm_create_pool(shm, fd, size);
        frame->buffer = wl_shm_pool_create_buffer(pool, 0, o->width, o->height, stride,
                                                  WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
    }
    ::close(fd);
    if (!frame->buffer) return {};
    frame->width = o->width;
    frame->height = o->height;
    frame->owner = o;
    wl_buffer_add_listener(frame->buffer, &kBufferListener, frame.get());
    return frame;
}

void frame_done(void* data, wl_callback* cb, uint32_t /*time*/) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    wl_callback_destroy(cb);
    o->frame_cb = nullptr;
    if (o->parent) render_output_with(o, ImplAccess::impl_of(o->parent));
}
const wl_callback_listener kFrameListener = { frame_done };

void render_output_with(OverlaySurface::OutputSurface* o, OverlaySurface::Impl* impl) {
    if (!o->configured || o->frame_cb || !o->redraw_pending) return;
    auto slot = std::find_if(o->frames.begin(), o->frames.end(),
        [](const auto& frame) { return !frame || !frame->busy; });
    if (slot == o->frames.end()) return; // a release callback will retry
    if (!*slot || (*slot)->width != o->width || (*slot)->height != o->height)
        *slot = make_frame(o, impl->shm);
    if (!*slot) return;
    auto& frame = **slot;

    // Clear old trails in the sparse memfd periodically. Only an idle buffer
    // can be discarded. On unsupported filesystems keep clearing by rectangle.
    if (frame.moves >= 90) frame.discard();
    auto* surface = cairo_image_surface_create_for_data(static_cast<uint8_t*>(frame.data),
        CAIRO_FORMAT_ARGB32, o->width, o->height, o->width * 4);
    auto* cr = cairo_create(surface);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    for (Rect r : frame.ink) cairo_rectangle(cr, r.x, r.y, r.w, r.h);
    cairo_fill(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    frame.ink.clear();

    // A single bounding box between widely separated pets can span an entire
    // 4K monitor. Record and replay each item within its actual ink extents.
    const Rect viewport{o->origin_x, o->origin_y, o->width, o->height};
    auto paint = [&](const std::function<void(cairo_t*)>& item) {
        const cairo_rectangle_t extent{0, 0, double(o->width), double(o->height)};
        auto* scene = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &extent);
        auto* recorder = cairo_create(scene);
        cairo_translate(recorder, -viewport.x, -viewport.y);
        item(recorder);
        cairo_destroy(recorder);
        double x, y, w, h;
        cairo_recording_surface_ink_extents(scene, &x, &y, &w, &h);
        if (w > 0 && h > 0) {
            frame.ink.push_back({int(x), int(y), int(w), int(h)});
            cairo_set_source_surface(cr, scene, 0, 0);
            cairo_rectangle(cr, x, y, w, h);
            cairo_fill(cr);
        }
        cairo_surface_destroy(scene);
    };
    const auto& draw = o->parent->draw_callback();
    if (draw) draw(paint, viewport);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);

    // When the last item leaves an output, return both frames' touched
    // pages. A still-busy frame will be reclaimed in buffer_release.
    if (frame.ink.empty() && !o->presented_ink.empty())
        for (auto& f : o->frames) if (f) f->discard();

    wl_surface_attach(o->surface, frame.buffer, 0, 0);
    for (const auto* region : {&o->presented_ink, &frame.ink})
        for (Rect r : *region) wl_surface_damage(o->surface, r.x, r.y, r.w, r.h);
    if (frame.ink != o->presented_ink) ++frame.moves;
    o->presented_ink = frame.ink;
    frame.busy = true;
    o->redraw_pending = false;
    o->frame_cb = wl_surface_frame(o->surface);
    wl_callback_add_listener(o->frame_cb, &kFrameListener, o);

    wl_surface_commit(o->surface);

    // Crucial: push the commit (and its frame_cb listener registration) to
    // the compositor immediately. Without this the compositor never sees our
    // updates between poll() wake-ups, which means it never sends a frame
    // callback, which means we never re-render — total stall.
    wl_display_flush(impl->display);
}


void layer_configure(void* data, zwlr_layer_surface_v1* surface,
                     uint32_t serial, uint32_t width, uint32_t height) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    o->width      = static_cast<int>(width);
    o->height     = static_cast<int>(height);
    o->configured = true;
    o->redraw_pending = true;
    zwlr_layer_surface_v1_ack_configure(surface, serial);
    if (o->parent) {
        auto* impl = ImplAccess::impl_of(o->parent);
        o->parent->set_input_regions(impl->regions);
        render_output_with(o, impl);
    }
}

void layer_closed(void* data, zwlr_layer_surface_v1*) {
    auto* o = static_cast<OverlaySurface::OutputSurface*>(data);
    auto* impl = ImplAccess::impl_of(o->parent);
    if (impl->pointer_focus == o) impl->clear_pointer_focus();
    o->close_layer();
#ifdef AYMM_CURSOR_SESSION
    o->drop_cursor();
#endif
}

const zwlr_layer_surface_v1_listener kLayerListener = { layer_configure, layer_closed };

// ---- wl_pointer listener ----------------------------------------------------

OverlaySurface::OutputSurface* find_output_by_surface(OverlaySurface::Impl* impl, wl_surface* s) {
    for (auto& o : impl->outputs) if (o->surface == s) return o.get();
    return nullptr;
}

void pointer_enter(void* data, wl_pointer*, uint32_t /*serial*/,
                   wl_surface* surface, wl_fixed_t sx, wl_fixed_t sy) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    auto* o = find_output_by_surface(impl, surface);
    if (!o) return;
    o->pointer_inside = true;
    o->pointer_x = wl_fixed_to_double(sx);
    o->pointer_y = wl_fixed_to_double(sy);
    impl->pointer_focus = o;
}

void pointer_leave(void* data, wl_pointer*, uint32_t /*serial*/, wl_surface* surface) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    auto* o = find_output_by_surface(impl, surface);
    if (o) o->pointer_inside = false;
    if (impl->pointer_focus == o) impl->clear_pointer_focus();
}

void pointer_motion(void* data, wl_pointer*, uint32_t /*time*/,
                    wl_fixed_t sx, wl_fixed_t sy) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    if (!impl->pointer_focus) return;
    impl->pointer_focus->pointer_x = wl_fixed_to_double(sx);
    impl->pointer_focus->pointer_y = wl_fixed_to_double(sy);
    auto* o = impl->pointer_focus;
    const auto& cb = impl->parent->pointer_callback();
    if (cb) cb(OverlaySurface::PointerEvent::Motion, 0, o->origin_x + o->pointer_x,
               o->origin_y + o->pointer_y);
}

void pointer_button(void* data, wl_pointer*, uint32_t /*serial*/, uint32_t /*time*/,
                    uint32_t button, uint32_t state) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    auto* o = impl->pointer_focus;
    if (!o || !impl->parent) return;
    const auto& cb = impl->parent->pointer_callback();
    if (!cb) return;
    const double gx = o->origin_x + o->pointer_x;
    const double gy = o->origin_y + o->pointer_y;
    using Event = OverlaySurface::PointerEvent;
    cb(state == WL_POINTER_BUTTON_STATE_PRESSED ? Event::Press : Event::Release, button, gx, gy);
}

void pointer_axis(void*, wl_pointer*, uint32_t, uint32_t, wl_fixed_t) {}
void pointer_frame(void*, wl_pointer*) {}
void pointer_axis_source(void*, wl_pointer*, uint32_t) {}
void pointer_axis_stop(void*, wl_pointer*, uint32_t, uint32_t) {}
void pointer_axis_discrete(void*, wl_pointer*, uint32_t, int32_t) {}
void pointer_axis_value120(void*, wl_pointer*, uint32_t, int32_t) {}
void pointer_axis_relative_direction(void*, wl_pointer*, uint32_t, uint32_t) {}

const wl_pointer_listener kPointerListener = {
    pointer_enter, pointer_leave, pointer_motion, pointer_button,
    pointer_axis, pointer_frame, pointer_axis_source, pointer_axis_stop,
    pointer_axis_discrete, pointer_axis_value120, pointer_axis_relative_direction,
#ifdef WL_POINTER_WARP_SINCE_VERSION
    nullptr, // seat bound at v7, below the version that sends warp
#endif
};

// Only subscribe to hotspot positions. No screenshot, cursor image or
// capture buffer is ever requested from the compositor.
void sync_cursor(OverlaySurface::Impl* impl, OverlaySurface::OutputSurface* o) {
#ifdef AYMM_CURSOR_SESSION
    using Session = ext_image_copy_capture_cursor_session_v1;
    static const ext_image_copy_capture_cursor_session_v1_listener listener{
        [](void*, Session*) {},
        [](void* data, Session*) {
            static_cast<OverlaySurface::OutputSurface*>(data)->pixel.reset();
        },
        [](void* data, Session*, int32_t x, int32_t y) {
            static_cast<OverlaySurface::OutputSurface*>(data)->pixel = CursorPos{x, y};
        },
        [](void*, Session*, int32_t, int32_t) {}
    };
    if (!impl->tracking || !impl->pointer || !impl->capture || !impl->sources || !o->surface) {
        o->drop_cursor();
        return;
    }
    if (o->cursor) return;
    auto* source = ext_output_image_capture_source_manager_v1_create_source(impl->sources, o->output);
    o->cursor = ext_image_copy_capture_manager_v1_create_pointer_cursor_session(
        impl->capture, source, impl->pointer);
    ext_image_copy_capture_cursor_session_v1_add_listener(o->cursor, &listener, o);
    ext_image_capture_source_v1_destroy(source);
#endif
}

void seat_capabilities(void* data, wl_seat* seat, uint32_t caps) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    const bool has_pointer = caps & WL_SEAT_CAPABILITY_POINTER;
    if (has_pointer && !impl->pointer) {
        impl->pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(impl->pointer, &kPointerListener, impl);
    } else if (!has_pointer && impl->pointer) {
        impl->clear_pointer_focus();
        wl_pointer_release(impl->pointer);
        impl->pointer = nullptr;
    }
    for (auto& o : impl->outputs) sync_cursor(impl, o.get());
}

void seat_name(void*, wl_seat*, const char*) {}

const wl_seat_listener kSeatListener = { seat_capabilities, seat_name };

void build_surface_for(OverlaySurface::OutputSurface* o, OverlaySurface::Impl* impl) {
    if (o->surface_built) return;
    if (!o->geom_done) return;
    o->surface_built = true;

    o->surface = wl_compositor_create_surface(impl->compositor);
    sync_cursor(impl, o);

    // Empty input region — overlay never steals input.
    wl_region* empty = wl_compositor_create_region(impl->compositor);
    wl_surface_set_input_region(o->surface, empty);
    wl_region_destroy(empty);

    o->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
        impl->layer_shell, o->surface, o->output,
        layer_to_proto(impl->layer), "aymm");

    zwlr_layer_surface_v1_set_anchor(o->layer_surface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP    | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM
      | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT   | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_size(o->layer_surface, 0, 0);
    zwlr_layer_surface_v1_set_exclusive_zone(o->layer_surface, -1);
    zwlr_layer_surface_v1_set_keyboard_interactivity(
        o->layer_surface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
    zwlr_layer_surface_v1_add_listener(o->layer_surface, &kLayerListener, o);

    wl_surface_commit(o->surface);
}

// ---- registry ---------------------------------------------------------------

void registry_global(void* data, wl_registry* reg, uint32_t name,
                     const char* interface, uint32_t version) {
    auto* p = static_cast<OverlaySurface::Impl*>(data);
    if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
        p->compositor = static_cast<wl_compositor*>(
            wl_registry_bind(reg, name, &wl_compositor_interface, std::min<uint32_t>(version, 4)));
    } else if (std::strcmp(interface, wl_shm_interface.name) == 0) {
        p->shm = static_cast<wl_shm*>(wl_registry_bind(reg, name, &wl_shm_interface, 1));
    } else if (std::strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
        p->layer_shell = static_cast<zwlr_layer_shell_v1*>(
            wl_registry_bind(reg, name, &zwlr_layer_shell_v1_interface,
                             std::min<uint32_t>(version, 4)));
    } else if (std::strcmp(interface, zxdg_output_manager_v1_interface.name) == 0) {
        p->output_manager = static_cast<zxdg_output_manager_v1*>(
            wl_registry_bind(reg, name, &zxdg_output_manager_v1_interface, std::min(version, 3u)));
        // Registry ordering is arbitrary. Also handle outputs announced before the manager.
        for (auto& o : p->outputs) bind_logical_output(o.get(), p->output_manager);
    } else if (std::strcmp(interface, wl_output_interface.name) == 0) {
        auto o = std::make_unique<OverlaySurface::OutputSurface>();
        o->parent      = p->parent;
        o->global_name = name;
        o->output      = static_cast<wl_output*>(
            wl_registry_bind(reg, name, &wl_output_interface, std::min<uint32_t>(version, 4)));
        wl_output_add_listener(o->output, &kOutputListener, o.get());
        bind_logical_output(o.get(), p->output_manager);
        p->outputs.push_back(std::move(o));
#ifdef AYMM_CURSOR_SESSION
    } else if (std::strcmp(interface, ext_image_copy_capture_manager_v1_interface.name) == 0) {
        p->capture = static_cast<ext_image_copy_capture_manager_v1*>(
            wl_registry_bind(reg, name, &ext_image_copy_capture_manager_v1_interface, 1));
    } else if (std::strcmp(interface, ext_output_image_capture_source_manager_v1_interface.name) == 0) {
        p->sources = static_cast<ext_output_image_capture_source_manager_v1*>(
            wl_registry_bind(reg, name, &ext_output_image_capture_source_manager_v1_interface, 1));
#endif
    } else if (!p->seat && std::strcmp(interface, wl_seat_interface.name) == 0 && version >= 5) {
        p->seat_name = name;
        p->seat = static_cast<wl_seat*>(
            wl_registry_bind(reg, name, &wl_seat_interface, std::min<uint32_t>(version, 7)));
        wl_seat_add_listener(p->seat, &kSeatListener, p);
    }
}
void registry_global_remove(void* data, wl_registry*, uint32_t name) {
    auto* impl = static_cast<OverlaySurface::Impl*>(data);
    if (impl->seat && impl->seat_name == name) {
        seat_capabilities(impl, impl->seat, 0);
        wl_seat_release(impl->seat);
        impl->seat = nullptr;
    }
    std::erase_if(impl->outputs, [&](const auto& output) {
        if (output->global_name != name) return false;
        if (impl->pointer_focus == output.get()) impl->clear_pointer_focus();
        return true;
    });
}
const wl_registry_listener kRegistryListener = { registry_global, registry_global_remove };

} // namespace

// ---- OverlaySurface methods -------------------------------------------------

OverlaySurface::OverlaySurface() : impl_(std::make_unique<Impl>()) { impl_->parent = this; }

OverlaySurface::~OverlaySurface() {
    if (!impl_) return;
    impl_->outputs.clear();
#ifdef AYMM_CURSOR_SESSION
    if (impl_->capture) ext_image_copy_capture_manager_v1_destroy(impl_->capture);
    if (impl_->sources) ext_output_image_capture_source_manager_v1_destroy(impl_->sources);
#endif
    if (impl_->output_manager) zxdg_output_manager_v1_destroy(impl_->output_manager);
    if (impl_->pointer) wl_pointer_release(impl_->pointer);
    if (impl_->seat)    wl_seat_release(impl_->seat);
    if (impl_->display) wl_display_disconnect(impl_->display);
}

void OverlaySurface::set_input_regions(const InputRegions& regions) {
    impl_->regions = regions;
    if (impl_->gnome) return;
    if (!impl_->compositor) return;
    for (auto& o : impl_->outputs) {
        if (!o->configured || !o->surface) continue;
        InputRegions local{};
        for (size_t i = 0; i < regions.size(); ++i) {
            const Rect r = regions[i];
            const int x = std::max(0, r.x - o->origin_x);
            const int y = std::max(0, r.y - o->origin_y);
            const int w = std::min(o->width, r.x + r.w - o->origin_x) - x;
            const int h = std::min(o->height, r.y + r.h - o->origin_y) - y;
            if (w > 0 && h > 0) local[i] = {x, y, w, h};
        }
        if (local == o->last_regions) continue;
        o->last_regions = local;
        wl_region* region = wl_compositor_create_region(impl_->compositor);
        for (const Rect r : local)
            if (r.w) wl_region_add(region, r.x, r.y, r.w, r.h);
        wl_surface_set_input_region(o->surface, region);
        wl_region_destroy(region);
    }
}

Rect OverlaySurface::output_at(double x, double y) const {
    if (impl_->gnome) {
        for (auto r : impl_->gnome->monitors()) if (r.contains(x, y)) return r;
        return {};
    }
    for (const auto& o : impl_->outputs) {
        const Rect r{o->origin_x, o->origin_y, o->width, o->height};
        if (o->configured && r.contains(x, y)) return r;
    }
    return {};
}

bool OverlaySurface::connect(const Config& cfg, std::string& err) {
    impl_->display = wl_display_connect(nullptr);
    if (!impl_->display) {
        // Most common cause: running as root (sudo / su -) inside a normal
        // user's Wayland session. WAYLAND_DISPLAY and XDG_RUNTIME_DIR are
        // not propagated, so wl_display_connect can't find the socket.
        const char* wd  = std::getenv("WAYLAND_DISPLAY");
        const char* xdg = std::getenv("XDG_RUNTIME_DIR");
        const bool is_root = (::getuid() == 0);
        std::string msg = "wl_display_connect failed: ";
        if (!wd || !*wd) {
            msg += "WAYLAND_DISPLAY is not set";
            if (is_root) {
                msg += " — you ran aymm as root (sudo / su -). Wayland sessions"
                       " belong to your normal user; root inherits an empty env."
                       " Run aymm as YOUR user, from a terminal opened inside"
                       " Hyprland or KDE Plasma.";
            } else {
                msg += " — open a terminal inside your Wayland session and try"
                       " again. SSH terminals don't have a Wayland session.";
            }
        } else if (!xdg || !*xdg) {
            msg += "XDG_RUNTIME_DIR is not set";
            if (is_root) {
                msg += " — you ran aymm as root, which strips the variable. Run"
                       " aymm as your normal user instead.";
            }
        } else {
            msg += "the socket at $XDG_RUNTIME_DIR/" + std::string(wd) +
                   " is not reachable. Is the compositor running and is your"
                   " user the owner of the socket?";
        }
        err = msg;
        return false;
    }
    impl_->layer           = cfg.overlay_layer;
    impl_->monitor_request = cfg.monitor;

    wl_registry* reg = wl_display_get_registry(impl_->display);
    wl_registry_add_listener(reg, &kRegistryListener, impl_.get());
    wl_display_roundtrip(impl_->display);   // globals announced
    wl_display_roundtrip(impl_->display);   // wl_output events arrive

    if (!impl_->layer_shell) {
        impl_->gnome = std::make_unique<GnomeOverlay>(*this, impl_->regions);
        return impl_->gnome->connect(cfg, err);
    }
    if (!impl_->compositor || !impl_->shm) {
        err = "compositor missing required globals (compositor/shm/wlr-layer-shell)";
        return false;
    }
    if (impl_->outputs.empty()) {
        err = "no wl_output bound from registry";
        return false;
    }

    // Filter outputs by name when a specific monitor was requested.
    if (cfg.monitor != "auto") {
        impl_->outputs.erase(
            std::remove_if(impl_->outputs.begin(), impl_->outputs.end(),
                [&](const std::unique_ptr<OutputSurface>& o){ return o->name != cfg.monitor; }),
            impl_->outputs.end());
        if (impl_->outputs.empty()) {
            err = "no wl_output matched monitor='" + cfg.monitor + "'";
            return false;
        }
    }

    impl_->ready = true;
    for (auto& o : impl_->outputs) build_surface_for(o.get(), impl_.get());
    wl_display_roundtrip(impl_->display); // first configure events
    return true;
}

bool OverlaySurface::uses_gnome() const {
    return bool(impl_->gnome);
}

int OverlaySurface::display_fd() const {
    return impl_->display ? wl_display_get_fd(impl_->display) : -1;
}

bool OverlaySurface::dispatch_pending() {
    if (!impl_->display) return false;
    while (wl_display_prepare_read(impl_->display) != 0) {
        if (wl_display_dispatch_pending(impl_->display) < 0) return false;
    }
    if (wl_display_flush(impl_->display) < 0 && errno != EAGAIN) {
        wl_display_cancel_read(impl_->display);
        return false;
    }
    pollfd pfd{ wl_display_get_fd(impl_->display), POLLIN, 0 };
    if (::poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) {
        if (wl_display_read_events(impl_->display) < 0) return false;
    } else {
        wl_display_cancel_read(impl_->display);
    }
    if (wl_display_dispatch_pending(impl_->display) < 0) return false;
    // Hot-plug callbacks may have bound an output or committed a new layer.
    return wl_display_flush(impl_->display) >= 0 || errno == EAGAIN;
}

void OverlaySurface::schedule_redraw() {
    if (impl_->gnome) return impl_->gnome->redraw();
    for (auto& o : impl_->outputs) {
        o->redraw_pending = true;
        render_output_with(o.get(), impl_.get());
    }
}

void OverlaySurface::set_tracking(bool enabled) {
    if (impl_->gnome) return impl_->gnome->set_tracking(enabled);
    impl_->tracking = enabled;
    for (auto& o : impl_->outputs) sync_cursor(impl_.get(), o.get());
    wl_display_flush(impl_->display);
}

const char* OverlaySurface::cursor_backend() const {
    if (impl_->gnome) return "GNOME Shell";
#ifdef AYMM_CURSOR_SESSION
    if (impl_->capture && impl_->sources) return "Wayland cursor session";
#endif
    return nullptr;
}

std::optional<CursorPos> OverlaySurface::cursor_position() const {
    if (impl_->gnome) return impl_->gnome->cursor();
#ifdef AYMM_CURSOR_SESSION
    for (const auto& o : impl_->outputs) {
        if (!o->configured || !o->pixel) continue;
        const int w = o->rotated ? o->phys_h : o->phys_w;
        const int h = o->rotated ? o->phys_w : o->phys_h;
        // The image can straddle two outputs. Only the output containing
        // the actual hotspot owns the position.
        if (!Rect{0, 0, w, h}.contains(o->pixel->x, o->pixel->y)) continue;
        return CursorPos{o->origin_x + int(int64_t(o->pixel->x) * o->width / w),
                         o->origin_y + int(int64_t(o->pixel->y) * o->height / h)};
    }
#endif
    return {};
}

Rect OverlaySurface::compositor_bounds() const {
    Rect r{};
    bool seen = false;
    auto include = [&](Rect output) {
        if (!seen) r = output;
        else {
            const int right = std::max(r.x + r.w, output.x + output.w);
            const int bottom = std::max(r.y + r.h, output.y + output.h);
            r.x = std::min(r.x, output.x);
            r.y = std::min(r.y, output.y);
            r.w = right - r.x;
            r.h = bottom - r.y;
        }
        seen = true;
    };
    if (impl_->gnome) {
        for (auto rect : impl_->gnome->monitors()) include(rect);
    } else {
        for (auto& o : impl_->outputs)
            if (o->configured) include({o->origin_x, o->origin_y, o->width, o->height});
    }
    return r;
}

Rect OverlaySurface::primary_output_rect() const {
    if (impl_->gnome) return impl_->gnome->monitors().front();
    for (const auto& o : impl_->outputs) {
        if (!o->configured) continue;
        const int ow = o->width  > 0 ? o->width  : o->phys_w;
        const int oh = o->height > 0 ? o->height : o->phys_h;
        return Rect{ o->origin_x, o->origin_y, ow, oh };
    }
    return Rect{};
}

OverlaySurface::Impl* OverlaySurface::__impl_for_callbacks() {
    return impl_.get();
}

} // namespace aymm
