#include "aymm/Notifier.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace aymm {

void Notifier::notify(std::string_view title,
                      std::string_view body,
                      std::string_view urgency) {
    if (!enabled_) return;

    const std::string title_s   { title };
    const std::string body_s    { body };
    const std::string urgency_s { urgency };

    // notify-send -u <urgency> -a aymm -- <title> <body>
    char* const argv[] = {
        const_cast<char*>("notify-send"),
        const_cast<char*>("-u"), const_cast<char*>(urgency_s.c_str()),
        const_cast<char*>("-a"), const_cast<char*>("aymm"),
        const_cast<char*>("--"),
        const_cast<char*>(title_s.c_str()),
        const_cast<char*>(body_s.c_str()),
        nullptr,
    };

    pid_t pid = 0;
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    // Don't inherit our SIGCHLD handler etc. — reap with WNOHANG below.

    const int rc = ::posix_spawnp(&pid, "notify-send", nullptr, &attr, argv, environ);
    posix_spawnattr_destroy(&attr);

    if (rc != 0) {
        if (!warned_once_) {
            warned_once_ = true;
            std::cerr << "aymm: notify-send not available (" << ::strerror(rc)
                      << "); notifications disabled until restart.\n";
            enabled_ = false;
        }
        return;
    }

    children_.push_back(pid);
    std::erase_if(children_, [](pid_t child) {
        const auto done = ::waitpid(child, nullptr, WNOHANG);
        return done == child || (done < 0 && errno == ECHILD);
    });
}

} // namespace aymm
