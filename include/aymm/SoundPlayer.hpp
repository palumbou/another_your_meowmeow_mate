#pragma once

#include <filesystem>
#include <string_view>
#include <sys/types.h>

namespace aymm {

class SoundPlayer {
public:
    ~SoundPlayer();
    void play(std::string_view clip, bool interrupt_meow = false);
    void reap();
    void stop();

private:
    bool spawn(const char* player);
    std::filesystem::path directory_;
    std::filesystem::path clip_;
    bool pipewire_ = true;
    pid_t pid_ = -1;
    bool music_ = false;
    bool unavailable_ = false;
};

} // namespace aymm
