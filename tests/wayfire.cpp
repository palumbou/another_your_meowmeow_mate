#include "aymm/WayfireCursorProvider.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <endian.h>
#include <iostream>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace {
void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
}

int main() {
    // Use a private socket. Never connect to the user's compositor.
    char dir[] = "/tmp/aymm-wayfire-XXXXXX";
    require(mkdtemp(dir), "mkdtemp");
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::snprintf(addr.sun_path, sizeof addr.sun_path, "%s/ipc", dir);
    int server = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
    require(server >= 0 && bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0 &&
            listen(server, 1) == 0, "listen");
    setenv("WAYFIRE_SOCKET", addr.sun_path, 1);
    auto cursor = aymm::make_wayfire_cursor();
    int peer = accept4(server, nullptr, nullptr, SOCK_NONBLOCK);
    unlink(addr.sun_path);
    rmdir(dir);
    close(server);
    require(cursor && peer >= 0, "connect");
    require(!cursor->poll() && !cursor->poll(), "unexpected initial position");
    char request[512]{};
    auto n = read(peer, request, sizeof request - 1);
    uint32_t length;
    std::memcpy(&length, request, 4);
    require(n == le32toh(length) + 4 && std::strstr(request + 4, "window-rules/get_cursor_position"),
            "expected one length-prefixed request");

    constexpr char json[] = R"({"result":"ok","pos":{"y": 120.5, "x": -2.25}})";
    length = htole32(sizeof(json) - 1);
    require(write(peer, &length, 2) == 2 && !cursor->poll(), "partial header");
    require(write(peer, reinterpret_cast<char*>(&length) + 2, 2) == 2 &&
            write(peer, json, 8) == 8 && !cursor->poll(), "partial reply");
    require(write(peer, json + 8, sizeof json - 9) == sizeof json - 9, "reply");
    auto pos = cursor->poll();
    require(pos && pos->x == -3 && pos->y == 120, "coordinates");
    length = htole32(0xffffffffu);
    require(write(peer, &length, 4) == 4 && !cursor->poll(), "oversized reply");
    close(peer);
    require(!cursor->poll(), "unexpected position after disconnect");
}
