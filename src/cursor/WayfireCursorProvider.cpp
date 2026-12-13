#include "aymm/WayfireCursorProvider.hpp"

#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <endian.h>
#include <iostream>
#include <limits>
#include <string_view>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace aymm {
namespace {

// IPC replies are little-endian length-prefixed JSON. Only the two numeric
// values inside "pos" are used. Coordinates may be fractional and negative.
std::optional<int> coordinate(std::string_view pos, std::string_view key) {
    auto offset = pos.find(key);
    if (offset == pos.npos) return {};
    offset = pos.find_first_not_of(" \t\r\n", offset + key.size());
    if (offset == pos.npos || pos[offset] != ':') return {};
    offset = pos.find_first_not_of(" \t\r\n", offset + 1);
    if (offset == pos.npos) return {};
    double value;
    auto [end, ec] = std::from_chars(pos.data() + offset, pos.data() + pos.size(), value);
    if (ec != std::errc{} || !std::isfinite(value) ||
        value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) return {};
    const auto separator = pos.find_first_not_of(" \t\r\n", end - pos.data());
    if (separator != pos.npos && pos[separator] != ',') return {};
    return int(std::floor(value));
}

class WayfireCursor final : public CursorProvider {
    int fd_ = -1;
    std::array<char, 1024> buf_{};
    size_t used_ = 0;
    bool waiting_ = false;

    std::optional<CursorPos> stop() {
        ::close(fd_);
        fd_ = -1;
        std::cerr << "aymm: Wayfire cursor IPC unavailable. Check the ipc and ipc-rules plugins.\n";
        return {};
    }

public:
    bool open() {
        const auto* path = std::getenv("WAYFIRE_SOCKET");
        sockaddr_un addr{};
        if (!path || !*path || std::strlen(path) >= sizeof(addr.sun_path)) return false;
        fd_ = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        addr.sun_family = AF_UNIX;
        std::memcpy(addr.sun_path, path, std::strlen(path) + 1);
        return fd_ >= 0 && ::connect(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
    }
    ~WayfireCursor() override { if (fd_ >= 0) ::close(fd_); }
    const char* name() const override { return "Wayfire"; }

    std::optional<CursorPos> poll() override {
        if (fd_ < 0) return {};
        std::optional<CursorPos> result;
        if (waiting_) {
            auto n = ::recv(fd_, buf_.data() + used_, buf_.size() - used_, 0);
            if (n < 0 && (errno == EAGAIN || errno == EINTR)) return {};
            if (n <= 0) return stop();
            used_ += n;
            if (used_ < 4) return {};
            uint32_t len;
            std::memcpy(&len, buf_.data(), 4);
            len = le32toh(len);
            if (len > buf_.size() - 4) return stop();
            if (used_ < len + 4) return {};
            std::string_view json(buf_.data() + 4, len);
            auto pos = json.find("\"pos\"");
            if (pos == json.npos) return stop();
            pos = json.find('{', pos);
            if (pos == json.npos) return stop();
            const auto end = json.find('}', pos);
            if (end == json.npos) return stop();
            json = json.substr(pos, end - pos);
            const auto x = coordinate(json, "\"x\""), y = coordinate(json, "\"y\"");
            if (!x || !y) return stop();
            result = CursorPos{*x, *y};
            waiting_ = false;
            used_ = 0;
        }
        // Pipeline one request, never wait on the compositor or queue a backlog.
        static constexpr char cmd[] = R"({"method":"window-rules/get_cursor_position","data":{}})";
        const uint32_t len = htole32(sizeof(cmd) - 1);
        std::array<char, 4 + sizeof(cmd) - 1> request;
        std::memcpy(request.data(), &len, 4);
        std::memcpy(request.data() + 4, cmd, sizeof(cmd) - 1);
        const auto n = ::send(fd_, request.data(), request.size(), MSG_NOSIGNAL);
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) return result;
        if (n != ssize_t(request.size())) return stop();
        waiting_ = true;
        return result;
    }
};

} // namespace

std::unique_ptr<CursorProvider> make_wayfire_cursor() {
    auto cursor = std::make_unique<WayfireCursor>();
    if (cursor->open()) return cursor;
    return {};
}

} // namespace aymm
