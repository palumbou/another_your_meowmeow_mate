#include "aymm/SoundPlayer.hpp"
#include "aymm/Choir.hpp"

#include <cerrno>
#include <csignal>
#include <iostream>
#include <spawn.h>
#include <sys/wait.h>

extern char** environ;

namespace aymm {

SoundPlayer::~SoundPlayer() { stop(); }

void SoundPlayer::reap() {
    if (pid_ <= 0) return;
    int status;
    const auto done = ::waitpid(pid_, &status, WNOHANG);
    if (done == 0 || (done < 0 && errno != ECHILD)) return;
    pid_ = -1;
    if (done > 0 && WIFEXITED(status) && WEXITSTATUS(status) != 0 && pipewire_) {
        // PipeWire tools may be installed on a PulseAudio-only desktop.
        pipewire_ = false;
        spawn("paplay");
    }
}

void SoundPlayer::stop() {
    reap();
    if (pid_ <= 0) return;
    ::kill(pid_, SIGTERM);
    while (::waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
    pid_ = -1;
}

bool SoundPlayer::spawn(const char* player) {
    char* const argv[] = {const_cast<char*>(player), const_cast<char*>(clip_.c_str()), nullptr};
    pid_t child;
    if (::posix_spawnp(&child, player, nullptr, nullptr, argv, environ) != 0) return false;
    pid_ = child;
    // A fallback to paplay starts the same recording again from the beginning.
    choir_started_.reset();
    if (clip_.filename() == choir_clip) choir_started_ = std::chrono::steady_clock::now();
    return true;
}

void SoundPlayer::play(std::string_view clip, bool music) {
    if (unavailable_) return;
    reap();
    if (pid_ > 0) {
        // Only a different song can interrupt playback.
        if (!music || clip_.filename() == clip) return;
        stop();
    }
    if (directory_.empty()) {
        std::error_code ec;
        const auto bin = std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
        for (const auto& candidate : {bin / "audio", bin.parent_path() / "share/aymm/audio",
                                      std::filesystem::path(AYMM_AUDIO_DIR)}) {
            if (std::filesystem::is_regular_file(candidate / "christmas.ogg", ec)) {
                directory_ = candidate;
                break;
            }
        }
    }
    if (!directory_.empty()) {
        clip_ = directory_ / clip;
        if (pipewire_ && spawn("pw-play")) return;
        pipewire_ = false;
        if (spawn("paplay")) return;
    }
    std::cerr << "aymm: sound unavailable. Check the audio assets and pw-play or paplay.\n";
    unavailable_ = true;
}

} // namespace aymm
