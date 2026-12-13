#include "GnomeOverlay.hpp"

#include <algorithm>
#include <cairo/cairo.h>
#include <iostream>

namespace aymm {

namespace {
constexpr char interface[] = "io.github.palumbou.Aymm1";
constexpr char path[] = "/io/github/palumbou/Aymm1";
}

bool GnomeOverlay::connect(const Config& cfg, std::string& err) {
    monitor_ = cfg.monitor;
    hz_ = std::clamp(cfg.cursor_poll_hz, 1, 120);
    GError* error = nullptr;
    proxy_ = g_dbus_proxy_new_for_bus_sync(G_BUS_TYPE_SESSION,
        GDBusProxyFlags(G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START | G_DBUS_PROXY_FLAGS_DO_NOT_LOAD_PROPERTIES),
        nullptr, "org.gnome.Shell", path, interface, nullptr, &error);
    auto* reply = proxy_ ? g_dbus_proxy_call_sync(proxy_, "Attach", nullptr,
        G_DBUS_CALL_FLAGS_NONE, 2000, nullptr, &error) : nullptr;
    if (!reply) {
        err = "No wlr-layer-shell. On GNOME Wayland install the extension (see README) "
              "and run gnome-extensions enable aymm@palumbou.github.io. ";
        if (error) {
            err += error->message;
            g_error_free(error);
        }
        return false;
    }
    const bool ok = layout(reply);
    g_variant_unref(reply);
    if (!ok) {
        err = "GNOME Shell returned no matching monitor for '" + monitor_ + "'";
        return false;
    }
    g_signal_connect(proxy_, "g-signal", G_CALLBACK(+[](GDBusProxy*, const char*, const char* name,
                                                       GVariant* params, gpointer data) {
        static_cast<GnomeOverlay*>(data)->signal(name, params);
    }), this);
    g_signal_connect(proxy_, "notify::g-name-owner", G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
        static_cast<GnomeOverlay*>(data)->owner_.quit();
    }), this);
    return true;
}

GnomeOverlay::~GnomeOverlay() {
    if (proxy_) {
        g_signal_handlers_disconnect_by_data(proxy_, this);
        g_object_unref(proxy_);
    }
}

bool GnomeOverlay::layout(GVariant* args) {
    if (!g_variant_is_of_type(args, G_VARIANT_TYPE("(a(siiii))"))) return false;
    GVariantIter* monitors;
    g_variant_get(args, "(a(siiii))", &monitors);
    const char* name;
    Rect r;
    std::vector<Rect> updated;
    while (g_variant_iter_loop(monitors, "(&siiii)", &name, &r.x, &r.y, &r.w, &r.h)) {
        if (r.w > 0 && r.h > 0 && (monitor_ == "auto" || monitor_ == name)) updated.push_back(r);
    }
    g_variant_iter_free(monitors);
    if (updated.empty()) return false;
    monitors_ = std::move(updated);
    return true;
}

void GnomeOverlay::signal(const char* name, GVariant* args) {
    if (g_str_equal(name, "Pointer") && g_variant_is_of_type(args, G_VARIANT_TYPE("(iiii)"))) {
        int type, button, x, y;
        g_variant_get(args, "(iiii)", &type, &button, &x, &y);
        if (!type) {
            cursor_ = owner_.output_at(x, y).w ? std::optional(CursorPos{x, y}) : std::nullopt;
        } else if (type >= 1 && type <= 4 && owner_.pointer_callback()) {
            using Event = OverlaySurface::PointerEvent;
            constexpr Event events[]{Event::Press, Event::Motion, Event::Release, Event::Cancel};
            owner_.pointer_callback()(events[type - 1], button, x, y);
        }
    } else if (g_str_equal(name, "Layout")) {
        if (layout(args)) redraw();
        else owner_.quit();
    } else if (g_str_equal(name, "Closed")) {
        owner_.quit();
    } else if (g_str_equal(name, "Ready")) {
        pending_ = false;
        if (dirty_) redraw();
    }
}

void GnomeOverlay::send(const char* method, GVariant* args) {
    g_dbus_proxy_call(proxy_, method, args, G_DBUS_CALL_FLAGS_NO_AUTO_START,
                      -1, nullptr, nullptr, nullptr);
}

void GnomeOverlay::set_tracking(bool enabled) {
    cursor_.reset();
    send("Track", g_variant_new("(i)", enabled ? hz_ : 0));
}

void GnomeOverlay::redraw() {
    // At most one frame in transit. A slow shell gets the newest pose only.
    dirty_ = pending_;
    if (pending_ || !owner_.draw_callback()) return;
    GVariantBuilder tiles, hits;
    g_variant_builder_init(&tiles, G_VARIANT_TYPE("a(iiiiay)"));
    g_variant_builder_init(&hits, G_VARIANT_TYPE("a(iiii)"));
    for (const Rect screen : monitors_) {
        for (const Rect r : regions_) {
            const int x = std::max(screen.x, r.x), y = std::max(screen.y, r.y);
            const int w = std::min(screen.x + screen.w, r.x + r.w) - x;
            const int h = std::min(screen.y + screen.h, r.y + r.h) - y;
            if (w > 0 && h > 0) g_variant_builder_add(&hits, "(iiii)", x, y, w, h);
        }
        const cairo_rectangle_t extent{double(screen.x), double(screen.y), double(screen.w), double(screen.h)};
        owner_.draw_callback()([&](const auto& item) {
            auto* scene = cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &extent);
            auto* recorder = cairo_create(scene);
            item(recorder);
            cairo_destroy(recorder);
            double x, y, w, h;
            cairo_recording_surface_ink_extents(scene, &x, &y, &w, &h);
            if (w > 0 && h > 0 && w * h <= 1024 * 1024) {
                auto* image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, int(w), int(h));
                auto* cr = cairo_create(image);
                cairo_set_source_surface(cr, scene, -x, -y);
                cairo_paint(cr);
                cairo_destroy(cr);
                cairo_surface_flush(image);
                if (cairo_surface_status(image) == CAIRO_STATUS_SUCCESS) {
                    auto* bytes = g_variant_new_from_data(G_VARIANT_TYPE("ay"),
                        cairo_image_surface_get_data(image), size_t(w) * size_t(h) * 4, TRUE,
                        [](gpointer p) { cairo_surface_destroy(static_cast<cairo_surface_t*>(p)); }, image);
                    g_variant_builder_add(&tiles, "(iiii@ay)", int(x), int(y), int(w), int(h), bytes);
                } else cairo_surface_destroy(image);
            }
            cairo_surface_destroy(scene);
        }, screen);
    }
    pending_ = true;
    send("Frame", g_variant_new("(a(iiiiay)a(iiii))", &tiles, &hits));
}

} // namespace aymm
