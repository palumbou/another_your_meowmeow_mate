#pragma once

#include "aymm/ActionState.hpp"
#include "aymm/Animation.hpp"
#include "aymm/Choir.hpp"
#include "aymm/Config.hpp"
#include "aymm/ControlSocket.hpp"
#include "aymm/CursorChaseBehavior.hpp"
#include "aymm/CursorProvider.hpp"
#include "aymm/EvdevCursorProvider.hpp"
#include "aymm/HyprlandCursorProvider.hpp"
#include "aymm/Notifier.hpp"
#include "aymm/NullCursorProvider.hpp"
#include "aymm/OverlaySurface.hpp"
#include "aymm/Pet.hpp"
#include "aymm/PetScene.hpp"
#include "aymm/ProceduralCat.hpp"
#include "aymm/SoundPlayer.hpp"
#include "aymm/PomodoroBehavior.hpp"
#include "aymm/PomodoroTimer.hpp"
#include "aymm/SpeechBubble.hpp"
#include "aymm/SpriteSheet.hpp"

#include <memory>
#include <optional>
#include <random>
#include <vector>

namespace aymm {

struct AppOptions {
    bool autostart_pomodoro = false;  // --pomodoro CLI flag
};

class App {
public:
    App(Config cfg, AppOptions opts = {});
    int run();

    // Handler for control-socket requests. Returns reply line.
    std::string handle_request(const std::string& req);

private:
    void on_tick();
    void update_season();
    void update_input();
    void on_pointer(OverlaySurface::PointerEvent event, uint32_t button, double gx, double gy);
    bool update_companions(bool initialize = false);
    bool singing() const { return choir_ != ChoirPose::Off; }
    bool focus() const;
    void draw(const OverlaySurface::Paint& paint, Rect viewport);
    void draw_main(cairo_t* cr);
    void draw_action(cairo_t* cr);
    void on_pomodoro_phase_changed(PomodoroPhase from, PomodoroPhase to);
    Vec2 focus_corner_position() const;
    void say(std::string_view text,
             std::chrono::milliseconds duration = std::chrono::milliseconds(4500),
             SpeechBubble::Style style = SpeechBubble::Style::Speech);

    Config                  cfg_;
    AppOptions              opts_;
    PomodoroTimer           pomodoro_;
    PomodoroPhase           last_pomodoro_phase_ = PomodoroPhase::Stopped;
    Pet                     pet_;
    PomodoroBehavior        pomodoro_behavior_;
    std::unique_ptr<CursorProvider> cursor_;
    EvdevCursorProvider*    evdev_ = nullptr;        // non-owning, when active
    std::minstd_rand        random_{std::random_device{}()};
    std::unique_ptr<CursorChaseBehavior> chase_;
    std::unique_ptr<SpriteSheet> sheet_;
    std::unique_ptr<AnimationResolver> animations_;
    OverlaySurface          overlay_;
    ControlSocket           control_;
    Notifier                notifier_;
    SpeechBubble            bubble_;
    ActionState             action_;
    int                     last_region_gx_ = -10000, last_region_gy_ = -10000;
    bool                    pet_visible_ = true;
    struct Companion {
        Pet pet;
        CatRenderer art;
        Pet::Clock::time_point decide_at{};
        bool playing = false;
    };
    std::vector<Companion>  companions_;
    CatRenderer             main_art_{4.0, coats.front()};
    SoundPlayer             sound_;
    ChoirPose               choir_ = ChoirPose::Off;
    Pet::Clock::time_point  next_meow_{};
    bool                    christmas_ = false;
    std::optional<ChristmasTree> tree_;
    std::optional<Vec2>     tree_grab_;
    bool                    tree_changed_ = false;
    TreeRenderer            tree_art_;
    int                     tree_frame_ = 0;
    std::optional<std::chrono::sys_time<std::chrono::minutes>> scene_minute_;
    std::optional<PomodoroTimer::TimePoint> quit_at_;
};

} // namespace aymm
