#include "aymm/KWinCursorProvider.hpp"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <gio/gio.h>
#include <iostream>
#include <string>
#include <unistd.h>

namespace aymm {
namespace {

constexpr char service[] = "org.kde.KWin";
constexpr char scripting[] = "org.kde.kwin.Scripting";
constexpr char xml[] = R"(<node><interface name="io.github.palumbou.Aymm">
  <method name="Move"><arg type="s" direction="in"/><arg type="s" direction="in"/></method>
</interface></node>)";

// Only a unique D-Bus connection name (validated below) and integers are
// interpolated. No user paths, environment strings or config text enter JS.
std::string script(const std::string& peer, int hz) {
    return "const peer = '" + peer + "';\nconst interval = " +
        std::to_string(1000 / std::clamp(hz, 1, 120)) + R"JS(;
const timer = new QTimer();
timer.interval = interval;
timer.singleShot = true;
function send() {
    const p = workspace.cursorPos;
    callDBus(peer, "/io/github/palumbou/Aymm", "io.github.palumbou.Aymm",
        "Move", String(Math.floor(p.x)), String(Math.floor(p.y)));
}
timer.timeout.connect(send);
workspace.cursorPosChanged.connect(function() {
    if (!timer.active) timer.start();
});
send();
// A killed process cannot call unloadScript in its destructor.
const check = new QTimer();
check.interval = 5000;
check.timeout.connect(function() {
    callDBus("org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "NameHasOwner", peer, function(alive) {
            if (!alive) {
                check.stop();
                callDBus("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting",
                    "unloadScript", "aymm-" + peer);
            }
        });
});
check.start();
)JS";
}

class KWinCursor final : public CursorProvider {
    GDBusConnection* bus_ = nullptr;
    guint registration_ = 0;
    int hz_ = 30;
    std::string owner_, plugin_;
    std::optional<CursorPos> pos_;

    GVariant* call(const char* dest, const char* path, const char* iface,
                   const char* method, GVariant* args, const char* result) {
        GError* error = nullptr;
        auto* reply = g_dbus_connection_call_sync(bus_, dest, path, iface, method, args,
            G_VARIANT_TYPE(result), G_DBUS_CALL_FLAGS_NO_AUTO_START, 1500, nullptr, &error);
        if (error) {
            std::cerr << "aymm: KWin " << method << ": " << error->message << '\n';
            g_error_free(error);
        }
        return reply;
    }

    static void move(GDBusConnection*, const char* sender, const char*, const char*, const char*,
                     GVariant* args, GDBusMethodInvocation* inv, void* data) {
        auto& self = *static_cast<KWinCursor*>(data);
        if (sender && self.owner_ == sender) {
            const char *x, *y;
            g_variant_get(args, "(&s&s)", &x, &y);
            self.pos_ = CursorPos{int(g_ascii_strtoll(x, nullptr, 10)), int(g_ascii_strtoll(y, nullptr, 10))};
        }
        g_dbus_method_invocation_return_value(inv, nullptr);
    }

public:
    bool start(int hz) {
        bus_ = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
        if (!bus_) return false;
        const std::string peer = g_dbus_connection_get_unique_name(bus_);
        if (peer.find_first_not_of(":.0123456789") != std::string::npos) return false;
        auto* owner = call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                           "GetNameOwner", g_variant_new("(s)", service), "(s)");
        if (!owner) return false;
        const char* name;
        g_variant_get(owner, "(&s)", &name);
        owner_ = name;
        g_variant_unref(owner);

        static const GDBusInterfaceVTable vtable{move, nullptr, nullptr, {}};
        auto* info = g_dbus_node_info_new_for_xml(xml, nullptr);
        registration_ = g_dbus_connection_register_object(bus_, "/io/github/palumbou/Aymm",
            info->interfaces[0], &vtable, this, nullptr, nullptr);
        g_dbus_node_info_unref(info);
        if (!registration_) return false;

        hz_ = hz;
        return load();
    }

    bool load() {
        const std::string peer = g_dbus_connection_get_unique_name(bus_);
        // KWin accepts a filename. Keep it private and unlink as soon as run returns.
        auto path = std::string(g_get_user_runtime_dir()) + "/aymm-kwin-XXXXXX";
        const auto js = script(peer, hz_);
        const int fd = g_mkstemp_full(path.data(), O_WRONLY | O_CLOEXEC, 0600);
        if (fd < 0) return false;
        ssize_t written;
        do {
            written = ::write(fd, js.data(), js.size());
        } while (written < 0 && errno == EINTR);
        ::close(fd);
        const auto plugin = "aymm-" + peer;
        GVariant* result = nullptr;
        if (written == ssize_t(js.size())) {
            result = call(owner_.c_str(), "/Scripting", scripting, "loadScript",
                          g_variant_new("(ss)", path.c_str(), plugin.c_str()), "(i)");
        }
        int id = -1;
        if (result) {
            g_variant_get(result, "(i)", &id);
            g_variant_unref(result);
            result = nullptr;
        }
        if (id >= 0) {
            plugin_ = plugin;
            const auto obj = "/Scripting/Script" + std::to_string(id);
            result = call(owner_.c_str(), obj.c_str(), "org.kde.kwin.Script", "run", nullptr, "()");
        }
        ::unlink(path.c_str());
        if (id < 0 || !result) return false;
        g_variant_unref(result);
        return true;
    }

    void unload() {
        if (!plugin_.empty()) {
            auto* result = call(owner_.c_str(), "/Scripting", scripting, "unloadScript",
                                g_variant_new("(s)", plugin_.c_str()), "(b)");
            if (result) g_variant_unref(result);
            plugin_.clear();
        }
        pos_.reset();
    }

    void set_visible(bool visible) override {
        if (!visible) unload();
        else if (plugin_.empty() && !load()) std::cerr << "aymm: unable to resume KWin tracking.\n";
    }

    ~KWinCursor() override {
        unload();
        if (registration_) g_dbus_connection_unregister_object(bus_, registration_);
        if (bus_) g_object_unref(bus_);
    }

    std::optional<CursorPos> poll() override { return pos_; }
    const char* name() const override { return "KWin"; }
};

} // namespace

std::unique_ptr<CursorProvider> make_kwin_cursor(int hz) {
    auto provider = std::make_unique<KWinCursor>();
    if (provider->start(hz)) return provider;
    return {};
}

} // namespace aymm
