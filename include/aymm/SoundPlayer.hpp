#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <string_view>
#include <sys/types.h>

namespace aymm {

class SoundPlayer {
public:
    ~SoundPlayer();
    void play(std::string_view clip, bool music = false);
    void reap();
    void stop();
    std::optional<std::chrono::steady_clock::time_point> choir_started() const {
        return pid_ > 0 ? choir_started_ : std::nullopt;
    }

private:
    bool spawn(const char* player);
    std::filesystem::path directory_;
    std::filesystem::path clip_;
    std::optional<std::chrono::steady_clock::time_point> choir_started_;
    bool pipewire_ = true;
    pid_t pid_ = -1;
    bool unavailable_ = false;
};

} // namespace aymm
