#include "aymm/App.hpp"
#include "aymm/KWinCursorProvider.hpp"
#include "aymm/WayfireCursorProvider.hpp"
#include "aymm/ProceduralCat.hpp"
#include "aymm/UserPersona.hpp"
#include "aymm/WaybarStatus.hpp"

#include <cairo/cairo.h>
#include <glib-unix.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <numbers>
#include <utility>
#include <sys/timerfd.h>
#include <tuple>
#include <unistd.h>

namespace aymm {

namespace {

bool hyprland_session_detected() {
    const char* sig = std::getenv("HYPRLAND_INSTANCE_SIGNATURE");
    return sig && *sig;
}

bool kde_session_detected() {
    const char* xdg = std::getenv("XDG_CURRENT_DESKTOP");
    if (xdg && std::strstr(xdg, "KDE")) return true;
    const char* full = std::getenv("KDE_FULL_SESSION");
    if (full && *full) return true;
    return false;
}

class DesktopCursor final : public CursorProvider {
    OverlaySurface& overlay_;
public:
    explicit DesktopCursor(OverlaySurface& overlay) : overlay_(overlay) {
        overlay_.set_tracking(true);
    }
    const char* name() const override { return overlay_.cursor_backend(); }
    std::optional<CursorPos> poll() override { return overlay_.cursor_position(); }
    void set_visible(bool visible) override { overlay_.set_tracking(visible); }
};

std::unique_ptr<CursorProvider> make_cursor_provider(const Config& cfg, OverlaySurface& overlay,
                                                     EvdevCursorProvider*& evdev) {
    const auto source = cfg.cursor_source;
    if (cfg.behavior == Behavior::Idle || source == CursorSource::Null)
        return std::make_unique<NullCursorProvider>();
    const bool automatic = source == CursorSource::Auto;
    if (automatic && overlay.uses_gnome())
        return std::make_unique<DesktopCursor>(overlay);
    if (source == CursorSource::Hyprland || (automatic && hyprland_session_detected())) {
        auto provider = std::make_unique<HyprlandCursorProvider>();
        if (provider->ready()) return provider;
    }
    if (source == CursorSource::KWin || (automatic && kde_session_detected())) {
        if (auto provider = make_kwin_cursor(cfg.cursor_poll_hz)) return provider;
    }
    if (source == CursorSource::Wayfire || (automatic && std::getenv("WAYFIRE_SOCKET"))) {
        if (auto provider = make_wayfire_cursor()) return provider;
    }
    if ((automatic || source == CursorSource::Wlroots) && !overlay.uses_gnome()
        && overlay.cursor_backend()) return std::make_unique<DesktopCursor>(overlay);
    if (source == CursorSource::Evdev) {
        auto provider = std::make_unique<EvdevCursorProvider>();
        if (provider->ready()) {
            evdev = provider.get();
            return provider;
        }
    }
    std::cerr << "aymm: global pointer unavailable. Cursor chase disabled. "
                 "Check cursor_source=auto and compositor support.\n";
    return std::make_unique<NullCursorProvider>();
}

// D-Bus messages and the existing Wayland/timer/control descriptors share
// one blocking wait. No bus polling loop, including while the pet is hidden.
struct EventSource {
    guint id = 0;
    GIOCondition events{};
    explicit EventSource(int fd) {
        if (fd < 0) return;
        id = g_unix_fd_add(fd, GIOCondition(G_IO_IN | G_IO_ERR | G_IO_HUP | G_IO_NVAL),
            [](int, GIOCondition condition, gpointer data) -> gboolean {
                static_cast<EventSource*>(data)->events = condition;
                return G_SOURCE_CONTINUE;
            }, this);
    }
    ~EventSource() { if (id) g_source_remove(id); }
    GIOCondition take() { return std::exchange(events, GIOCondition{}); }
};

} // namespace

App::App(Config cfg, AppOptions opts)
  : cfg_(std::move(cfg)),
    opts_(opts),
    pomodoro_(PomodoroConfig{
        cfg_.pomodoro_study_minutes,
        cfg_.pomodoro_break_minutes,
        cfg_.pomodoro_long_break_minutes,
        cfg_.pomodoro_sessions_before_long_break,
        cfg_.pomodoro_auto_start,
        cfg_.pomodoro_show_notifications}),
    pomodoro_behavior_(pet_, pomodoro_, cfg_.movement_speed, cfg_.idle_distance)
{
    if (cfg_.cat_count > 1) {
        auto deck = coats;
        std::shuffle(deck.begin(), deck.end(), random_);
        main_art_ = CatRenderer{4.0, deck.front()};
        for (int i = 1; i < std::min<int>(cfg_.cat_count, deck.size()); ++i)
            companions_.push_back({Pet{}, CatRenderer{3.1, deck.at(i)}});
    }
    pet_.speed         = cfg_.movement_speed;
    pet_.idle_distance = cfg_.idle_distance;

    if (!cfg_.sprite_dir.empty()) {
        std::string err;
        sheet_ = SpriteSheet::load(cfg_.sprite_dir, err);
        if (sheet_) {
            animations_ = std::make_unique<AnimationResolver>(*sheet_);
        } else {
            std::cerr << "aymm: sprite sheet load failed: " << err
                      << "  (drawing the procedural cat instead).\n";
        }
    }

    notifier_.set_enabled(cfg_.pomodoro_show_notifications);

    // Pomodoro auto-start: either the config flag is on, or --pomodoro
    // was passed on the command line.
    if (opts_.autostart_pomodoro || (cfg_.enable_pomodoro && cfg_.pomodoro_auto_start)) {
        pomodoro_.start();
    }
    const bool starting_in_focus = (pomodoro_.phase() == PomodoroPhase::Focus);

    if (starting_in_focus) {
        // The cat is going straight into the basket to sleep — shouting
        // "Welcome back" while it's curling up doesn't make sense. Fire the
        // Focus phase-change handler instead so the user gets the proper
        // "Focus session started" notification + bubble.
        on_pomodoro_phase_changed(PomodoroPhase::Stopped, PomodoroPhase::Focus);
    } else {
        const auto& persona = UserPersona::active();
        const std::string greet = std::string(persona.greeting()) + "!";
        notifier_.notify("aymm", "🐈 " + greet, "low");
        say(greet);
    }

    last_pomodoro_phase_ = pomodoro_.phase();
}

void App::say(std::string_view text, std::chrono::milliseconds duration,
              SpeechBubble::Style style) {
    bubble_.say(text, duration, style);
}

int App::run() {
    std::string err;
    if (!overlay_.connect(cfg_, err)) {
        std::cerr << "aymm: " << err << "\n";
        return 1;
    }

    cursor_ = make_cursor_provider(cfg_, overlay_, evdev_);
    std::cerr << "aymm: cursor provider = " << cursor_->name() << "\n";
    chase_ = std::make_unique<CursorChaseBehavior>(pet_, *cursor_, random_);
    const Rect bounds  = overlay_.compositor_bounds();
    const Rect primary = overlay_.primary_output_rect();

    pet_.position.x = primary.x + primary.w / 2.0;
    pet_.position.y = primary.y + primary.h / 2.0;

    // If Pomodoro auto-started in the constructor (--pomodoro flag or config
    // auto-start), on_tick will see Focus phase and start walking the cat
    // toward the configured corner. No teleport — the cat takes itself to
    // the basket.

    // Hand the evdev provider its clamping rectangle and a sensible initial
    // cursor position. Hyprland provider doesn't need this (it reports
    // absolute compositor coordinates).
    if (evdev_) {
        evdev_->set_bounds(bounds.x, bounds.y, bounds.w, bounds.h);
        evdev_->set_position(static_cast<int>(pet_.position.x),
                             static_cast<int>(pet_.position.y));
    }

    update_season();
    update_companions(true);
    update_input();
    overlay_.set_draw([this](const OverlaySurface::Paint& paint, Rect output) {
        draw(paint, output);
    });
    overlay_.schedule_redraw();

    overlay_.set_pointer_callback([this](auto event, uint32_t button, double gx, double gy) {
        on_pointer(event, button, gx, gy);
    });

    if (control_.bind_listen() < 0) {
        std::cerr << "aymm: control socket bind failed (errno="
                  << errno << "); CLI commands will not reach this daemon.\n";
    }

    const int tick_hz = std::clamp(cfg_.cursor_poll_hz, 1, 1000);
    const int tfd = ::timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if (tfd < 0) {
        std::perror("aymm: tick timer");
        return 1;
    }

    EventSource display(overlay_.display_fd()), timer(tfd), control(control_.listen_fd());
    const auto pose = [this] {
        return std::tuple{pet_.position.x, pet_.position.y, pet_.fsm.state(),
                          pet_.fsm.direction(), pet_.fsm.frame(), choir_};
    };
    bool had_bubble = bubble_.active();
    int armed_hz = -1;

    while (!overlay_.should_quit() && (!quit_at_ || PomodoroTimer::Clock::now() < *quit_at_)) {
        // A hidden pet only needs ticks to service a running timer or a pending farewell.
        const auto phase = pomodoro_.phase();
        const bool needs_clock = quit_at_ || (phase != PomodoroPhase::Stopped && phase != PomodoroPhase::Paused);
        // Even a low cursor polling rate must catch the short syllables.
        const int visible_hz = (singing() || sound_.choir_started()) ? 30 : tick_hz;
        const int hz = pet_visible_ ? visible_hz : static_cast<int>(needs_clock);
        if (hz != armed_hz) {
            const long ns = hz ? 1'000'000'000L / hz : 0;
            itimerspec spec{};
            spec.it_value = {ns / 1'000'000'000L, ns % 1'000'000'000L};
            spec.it_interval = spec.it_value;
            if (::timerfd_settime(tfd, 0, &spec, nullptr) < 0) {
                std::perror("aymm: tick timer");
                ::close(tfd);
                return 1;
            }
            armed_hz = hz;
        }
        g_main_context_iteration(nullptr, TRUE);
        const auto display_events = display.take();
        if (display_events & (G_IO_ERR | G_IO_HUP | G_IO_NVAL)) break;
        if ((display_events & G_IO_IN) && !overlay_.dispatch_pending()) break;
        if (timer.take() & G_IO_IN) {
            uint64_t exp;
            (void)!::read(tfd, &exp, sizeof(exp));
            const auto previous_pose = pose();
            const int previous_frame = pet_.fsm.frame();
            const bool had_action = action_.active();
            if (pet_visible_) update_season();
            on_tick();
            // Keep the pendulums in phase when the pet changes pose or direction.
            if (tree_ && !focus() && pet_.fsm.frame() != previous_frame)
                tree_frame_ = (tree_frame_ + 1) % 24;
            const bool friends_moved = pet_visible_ && update_companions();
            if (pet_visible_ && (tree_changed_ || pet_.position.x != std::get<0>(previous_pose) ||
                                 pet_.position.y != std::get<1>(previous_pose))) update_input();
            const bool has_bubble = bubble_.active();
            if (pet_visible_ && (tree_changed_ || friends_moved || pose() != previous_pose || had_action ||
                                action_.active() || had_bubble || has_bubble))
                overlay_.schedule_redraw();
            tree_changed_ = false;
            had_bubble = has_bubble;
        }
        if (control.take() & G_IO_IN) {
            control_.accept_one([this](const std::string& r){ return handle_request(r); });
        }
    }

    ::close(tfd);
    return 0;
}

void App::on_tick() {
    const auto now = PomodoroTimer::Clock::now();
    pomodoro_.tick(now);
    if (pomodoro_.phase() != last_pomodoro_phase_) {
        on_pomodoro_phase_changed(last_pomodoro_phase_, pomodoro_.phase());
        last_pomodoro_phase_ = pomodoro_.phase();
    }
    action_.update(now);
    if (!pet_visible_) return;
    pomodoro_behavior_.apply();
    if (action_.active() || focus()) chase_->leave_tree();

    if (cfg_.sound_enabled) {
        sound_.reap();
        const auto start = sound_.choir_started();
        choir_ = start ? choir_pose(std::chrono::duration_cast<std::chrono::milliseconds>(now - *start))
                       : ChoirPose::Off;
        if (now >= next_meow_) {
            if (next_meow_ != Pet::Clock::time_point{} && !singing() && !focus() && !quit_at_) {
                constexpr const char* calls[] = {"meow-1.ogg", "meow-2.ogg", "meow-3.ogg"};
                sound_.play(calls[std::uniform_int_distribution<int>(0, 2)(random_)]);
            }
            auto delay = std::uniform_int_distribution<int>(cfg_.meow_min_seconds, cfg_.meow_max_seconds);
            next_meow_ = now + std::chrono::seconds(delay(random_));
        }
    }

    // Keep the cats where they are. Pomodoro and the tree's lights keep ticking.
    if (singing()) {
        pet_.has_target = false;
        pet_.fsm.set_state(PetState::Idle, now);
        pet_.fsm.tick(now, false);
        return;
    }

    // Active right-click action takes precedence over chase / pomodoro.
    if (action_.active()) {
        switch (action_.current()) {
            case ActionState::Effect::Ball: {
                // Chase the yarn ball but stop ~40 px short so the ball
                // doesn't end up under the cat's belly.
                const double dx = action_.prop_x - pet_.position.x;
                const double dy = action_.prop_y - pet_.position.y;
                const double dist = std::sqrt(dx * dx + dy * dy);
                if (dist <= 40.0) {
                    pet_.has_target = false;
                    if (pet_.fsm.state() == PetState::Run) {
                        pet_.fsm.set_state(PetState::Idle, now);
                    }
                } else {
                    pet_.target.x = action_.prop_x;
                    pet_.target.y = action_.prop_y;
                    pet_.has_target = true;
                }
                pet_.step(now, 40.0);
                return;
            }
            case ActionState::Effect::Food:
            case ActionState::Effect::Purr:
            case ActionState::Effect::Scratch:
                // Stay put; rendered visuals go on top in draw().
                pet_.has_target = false;
                pet_.fsm.set_state(PetState::Idle, now);
                pet_.fsm.tick(now, false);
                return;
            default: break;
        }
    }

    // Pomodoro gate: any time a Pomodoro session is running, the cat behavior
    // is dictated by the phase. The config-level `enable_pomodoro` flag only
    // affects whether the timer auto-starts; it does NOT gate the behavior.
    bool should_chase = (cfg_.behavior == Behavior::CursorChase);
    if (pomodoro_.phase() != PomodoroPhase::Stopped) {
        const auto active = (pomodoro_.phase() == PomodoroPhase::Paused)
                          ? pomodoro_.paused_phase() : pomodoro_.phase();
        if (active == PomodoroPhase::Focus) {
            // Walk the cat toward the configured focus corner using the same
            // mechanics as cursor chase. When close enough, settle into Sleep.
            // No teleport — at the end of a Break the cat runs back to its
            // basket on its own paws.
            const Vec2 corner = focus_corner_position();
            const double dx = corner.x - pet_.position.x;
            const double dy = corner.y - pet_.position.y;
            const double dist = std::sqrt(dx * dx + dy * dy);
            if (dist <= pet_.idle_distance) {
                if (pet_.fsm.state() != PetState::Sleep) {
                    pet_.fsm.set_state(PetState::Sleep, now);
                }
                pet_.has_target = false;
            } else {
                pet_.target = corner;
                pet_.has_target = true;
            }
            pet_.step(now);
            return;
        }
    }

    if (tree_grab_) {
        pet_.has_target = false;
        pet_.fsm.set_state(PetState::Idle, now);
        pet_.fsm.tick(now, false);
        return;
    }
    if (should_chase) {
        chase_->update(now, tree_);
    } else {
        pet_.has_target = false;
        pet_.step(now);
    }
}

Vec2 App::focus_corner_position() const {
    const Rect r = overlay_.primary_output_rect();
    if (r.w <= 0 || r.h <= 0) return { pet_.position.x, pet_.position.y };
    const int pad = std::max(40, cfg_.pomodoro_focus_padding);
    switch (cfg_.pomodoro_focus_corner) {
        case FocusCorner::None:        return { pet_.position.x, pet_.position.y };
        case FocusCorner::Center:      return { r.x + r.w / 2.0,       r.y + r.h / 2.0       };
        case FocusCorner::TopLeft:     return { double(r.x + pad),     double(r.y + pad)     };
        case FocusCorner::TopRight:    return { double(r.x + r.w - pad), double(r.y + pad)   };
        case FocusCorner::BottomLeft:  return { double(r.x + pad),     double(r.y + r.h - pad) };
        case FocusCorner::BottomRight:
        default:                       return { double(r.x + r.w - pad), double(r.y + r.h - pad) };
    }
}

void App::on_pomodoro_phase_changed(PomodoroPhase from, PomodoroPhase to) {
    const auto& persona = UserPersona::active();
    const std::string honor { persona.honorific() };

    // Notifications and bubbles can both carry emoji now: the bubble goes
    // through Pango, the notification daemon uses the system font stack
    // — both end up at Noto Color Emoji or whatever's installed. The
    // notification body is prefixed with 🐈 so the popup reads obviously
    // as coming from aymm.
    auto announce = [&](std::string_view body, std::string_view bubble,
                        std::string_view urgency,
                        SpeechBubble::Style style = SpeechBubble::Style::Speech) {
        if (cfg_.pomodoro_show_notifications) {
            const std::string with_icon = "🐈 " + std::string(body);
            notifier_.notify("aymm", with_icon, urgency);
        }
        say(bubble, std::chrono::milliseconds(4500), style);
    };

    // Entering Focus does NOT teleport the cat anymore — on_tick walks it
    // toward focus_corner_position() and only sets PetState::Sleep when it
    // gets close enough. We use Status (no tail) bubble style during focus
    // because the cat is going to sleep — a speech bubble would imply it's
    // talking while curled up in the basket.

    switch (to) {
        case PomodoroPhase::Focus:
            if (from == PomodoroPhase::Stopped) {
                announce("Focus session started" + honor + ".",
                         "💤 Focus time" + honor,
                         "low",
                         SpeechBubble::Style::Status);
            } else {
                announce("Back to focus" + honor + ". You've got this.",
                         "💤 Back to focus" + honor,
                         "low",
                         SpeechBubble::Style::Status);
            }
            break;
        case PomodoroPhase::Break:
            announce("Your break awaits" + honor + ".",
                     "Break time" + honor + " 🐾",
                     "normal");
            break;
        case PomodoroPhase::LongBreak:
            announce("Long break time" + honor + " — go stretch.",
                     "Long break" + honor + " 🐾",
                     "normal");
            break;
        default: break;
    }
}

void App::on_pointer(OverlaySurface::PointerEvent event, uint32_t button, double gx, double gy) {
    using Event = OverlaySurface::PointerEvent;
    constexpr uint32_t left = 0x110, right = 0x111;
    if (event == Event::Cancel || !pet_visible_) {
        tree_grab_.reset();
        return;
    }
    if (tree_grab_ && tree_) {
        if (event == Event::Press && button == right && cfg_.sound_enabled && tree_->contains(gx, gy)) {
            sound_.play(choir_clip, true);
        } else if (event == Event::Motion || (event == Event::Release && button == left)) {
            Rect screen = overlay_.output_at(gx, gy);
            if (!screen.w) screen = tree_->output;
            const auto before = *tree_;
            tree_->move_to(screen, gx - tree_grab_->x, gy - tree_grab_->y);
            tree_changed_ |= tree_->x != before.x || tree_->y != before.y || screen != before.output;
            if (event == Event::Release) tree_grab_.reset();
        }
        return;
    }
    if (event != Event::Press) return;
    if (tree_ && tree_->contains(gx, gy)) {
        if (button == left) {
            tree_grab_ = Vec2{gx - tree_->x, gy - tree_->y};
            chase_->leave_tree();
        } else if (button == right && cfg_.sound_enabled) {
            sound_.play("christmas.ogg", true);
        }
        return;
    }
    if (singing() || button != right || std::hypot(gx - pet_.position.x, gy - pet_.position.y) > 100.0) return;
    const Direction d = pet_.fsm.direction();
    const bool east = d == Direction::None || d == Direction::E || d == Direction::NE || d == Direction::SE;
    action_.trigger_next(ActionState::Clock::now(), pet_.position.x, pet_.position.y, east);
}

void App::update_season() {
    const auto now = std::chrono::system_clock::now();
    const auto minute = std::chrono::floor<std::chrono::minutes>(now);
    if (scene_minute_ != minute) {
        christmas_ = is_christmas(std::chrono::system_clock::to_time_t(now));
        scene_minute_ = minute;
    }

    if (!christmas_) {
        if (tree_) {
            tree_.reset();
            tree_grab_.reset();
            tree_changed_ = true;
        }
        return;
    }
    // A drag lasts for the session. Reposition only when its output changes.
    if (tree_) {
        const auto screen = overlay_.output_at(tree_->x, tree_->y - 1);
        if (screen == tree_->output) return;
        tree_grab_.reset();
        chase_->leave_tree();
        tree_changed_ = true;
        if (screen.w) {
            tree_->move_to(screen, tree_->x, tree_->y);
            return;
        }
        tree_.reset();
    }
    const auto primary = overlay_.primary_output_rect();
    if (primary.w && primary.h) {
        tree_ = ChristmasTree::place(primary);
        tree_changed_ = true;
    }
}

bool App::focus() const {
    return (pomodoro_.phase() == PomodoroPhase::Paused ? pomodoro_.paused_phase()
                                                       : pomodoro_.phase()) == PomodoroPhase::Focus;
}

void App::update_input() {
    OverlaySurface::InputRegions areas{};
    if (pet_visible_) {
        const int x = static_cast<int>(pet_.position.x), y = static_cast<int>(pet_.position.y);
        if (std::abs(x - last_region_gx_) > 10 || std::abs(y - last_region_gy_) > 10) {
            last_region_gx_ = x;
            last_region_gy_ = y;
        }
        areas[0] = {last_region_gx_ - 55, last_region_gy_ - 55, 110, 110};
        if (tree_) {
            const auto branches = tree_->hit_areas();
            std::copy(branches.begin(), branches.end(), areas.begin() + 1);
        }
    }
    overlay_.set_input_regions(areas);
}

bool App::update_companions(bool initialize) {
    if (companions_.empty() || singing()) return false;
    const auto now = Pet::Clock::now();
    const Rect primary = overlay_.primary_output_rect();
    if (!primary.w || !primary.h) return false;
    const bool quiet = focus();
    bool changed = false;
    for (size_t i = 0; i < companions_.size(); ++i) {
        auto& friend_cat = companions_[i];
        Pet& cat = friend_cat.pet;
        const Vec2 before = cat.position;
        const auto state = cat.fsm.state();
        const int frame = cat.fsm.frame();
        const bool was_playing = friend_cat.playing;
        Rect output = overlay_.output_at(before.x, before.y);
        if (!output.w || initialize) output = primary;
        const int pad_x = std::min(65, output.w / 2);
        const int pad_y = std::min(60, output.h / 2);
        auto destination = [&] {
            std::uniform_int_distribution<int> x(output.x + pad_x, output.x + output.w - pad_x);
            std::uniform_int_distribution<int> y(output.y + pad_y, output.y + output.h - pad_y);
            Vec2 point{};
            for (int attempt = 0; attempt < 12; ++attempt) {
                point = {double(x(random_)), double(y(random_))};
                auto near = [&](Vec2 other) {
                    return std::abs(point.x - other.x) < 121 && std::abs(point.y - other.y) < 122;
                };
                if (near(pet_.position)) continue;
                if (tree_ && std::abs(point.x - tree_->x) < 125 &&
                    point.y > tree_->y - 245 && point.y < tree_->y + 60) continue;
                if (std::none_of(companions_.begin(), companions_.end(), [&](const Companion& other) {
                        return &other != &friend_cat && near(other.pet.has_target ? other.pet.target : other.pet.position);
                    })) break;
            }
            return point;
        };
        auto pause = [&](int low, int high) {
            return now + std::chrono::seconds(std::uniform_int_distribution<int>(low, high)(random_));
        };
        if (initialize || !output.contains(before.x, before.y)) {
            cat.position = destination();
            cat.has_target = false;
            cat.fsm.set_state(PetState::Idle, now);
            friend_cat.decide_at = pause(2, 8);
        }
        if (quiet) {
            cat.has_target = false;
            cat.fsm.set_state(PetState::Sleep, now);
            friend_cat.playing = false;
            friend_cat.decide_at = now;
        } else if (cat.has_target) {
            cat.step(now, 2.0);
            if (cat.fsm.state() == PetState::Idle) {
                cat.has_target = false;
                friend_cat.decide_at = pause(3, 10);
            }
        } else if (now >= friend_cat.decide_at) {
            const int choice = std::uniform_int_distribution<int>(0, 4)(random_);
            friend_cat.playing = choice == 1;
            if (choice == 0) {
                cat.fsm.set_state(PetState::Sleep, now);
                friend_cat.decide_at = pause(14, 35);
            } else if (choice <= 2) {
                cat.fsm.set_state(PetState::Idle, now);
                friend_cat.decide_at = pause(4, 9);
            } else {
                cat.target = destination();
                cat.speed = std::uniform_int_distribution<int>(3, 6)(random_);
                cat.has_target = std::hypot(cat.target.x - before.x, cat.target.y - before.y) > 2.0;
                friend_cat.decide_at = pause(3, 7);
            }
        }
        if (!cat.has_target) cat.fsm.tick(now, false);
        changed |= before.x != cat.position.x || before.y != cat.position.y ||
                   state != cat.fsm.state() || frame != cat.fsm.frame() || was_playing != friend_cat.playing;
    }
    return changed;
}

void App::draw(const OverlaySurface::Paint& paint, Rect viewport) {
    if (!pet_visible_) return;
    if (tree_ && viewport.contains(tree_->x, tree_->y - 1)) {
        paint([&](cairo_t* cr) {
            tree_art_.draw(cr, *tree_, tree_frame_, chase_->playing_side(), focus());
        });
    }
    const Rect nearby{viewport.x - 70, viewport.y - 70, viewport.w + 140, viewport.h + 140};
    for (size_t i = 0; i < companions_.size(); ++i) {
        auto& companion = companions_[i];
        const Pet& cat = companion.pet;
        if (!nearby.contains(cat.position.x, cat.position.y)) continue;
        paint([&](cairo_t* cr) {
            if (singing()) {
                companion.art.sing(cr, cat.position, cat.fsm.direction(), pet_.fsm.frame() + 3 * i,
                                   christmas_, choir_);
                return;
            }
            const int frame = cat.fsm.frame() + 3 * i;
            const double reach = companion.playing ? tree_paw_reach(frame * 2) : -1;
            companion.art.draw(cr, cat.position, cat.fsm.state(), cat.fsm.direction(),
                               frame, christmas_, reach);
            if (companion.playing) {
                // A felt ball rolls forward on contact, then back to the paw.
                const double x = cat.position.x + 43 + 10 * std::sin(frame * 0.52);
                cairo_arc(cr, x, cat.position.y + 27, 8, 0, 2 * std::numbers::pi);
                cairo_set_source_rgb(cr, 0.94, 0.53, 0.62);
                cairo_fill_preserve(cr);
                cairo_set_source_rgb(cr, 0.33, 0.28, 0.35);
                cairo_set_line_width(cr, 1.5);
                cairo_stroke(cr);
            }
        });
    }
    paint([&](cairo_t* cr) { draw_main(cr); });
}

void App::draw_main(cairo_t* cr) {
    const int frame = pet_.fsm.frame();
    const auto playing = chase_->playing_side();
    const bool from_right = playing == TreeSide::Right;
    if (sheet_ && animations_) {
        const auto* song = singing() ? sheet_->animation("sing") : nullptr;
        const auto* af = song && !song->frames.empty() ? song :
            animations_->resolve(playing ? PetState::Scratch : pet_.fsm.state(), pet_.fsm.direction());
        if (playing && (!af || af->frames.empty()))
            af = animations_->resolve(PetState::Idle, pet_.fsm.direction());
        if (af && !af->frames.empty()) {
            const auto index = af == song
                ? std::min(static_cast<size_t>(choir_) - 1, af->frames.size() - 1)
                : frame % af->frames.size();
            const auto [col, row] = af->frames[index];
            cairo_save(cr);
            const double dx = pet_.position.x - sheet_->frame_w() / 2.0;
            const double dy = pet_.position.y - sheet_->frame_h() / 2.0;
            cairo_translate(cr, dx, dy);
            if (playing) {
                const double reach = tree_paw_reach(tree_frame_);
                const double step = reach * std::clamp(56.0 - sheet_->frame_w() / 2.0, 0.0, 56.0);
                cairo_translate(cr, from_right ? -step : step, reach * 9.0);
            }
            if (af->mirror_x != from_right) {
                cairo_scale(cr, -1, 1);
                cairo_translate(cr, -static_cast<double>(sheet_->frame_w()), 0);
            }
            cairo_set_source_surface(cr, sheet_->surface(),
                -static_cast<double>(col * sheet_->frame_w()),
                -static_cast<double>(row * sheet_->frame_h()));
            cairo_rectangle(cr, 0, 0, sheet_->frame_w(), sheet_->frame_h());
            cairo_fill(cr);
            cairo_restore(cr);
        }
    } else if (singing()) {
        main_art_.sing(cr, pet_.position, pet_.fsm.direction(), frame, christmas_, choir_);
    } else {
        // The built-in poses share the same scale and origin.
        auto pose = pet_.fsm.state();
        auto direction = pet_.fsm.direction();
        double reach = playing ? tree_paw_reach(tree_frame_) : -1;
        if (action_.active() && !pet_.has_target) {
            pose = PetState::Idle;
            if (action_.current() != ActionState::Effect::Purr)
                direction = action_.prop_x < pet_.position.x ? Direction::W : Direction::E;
            if (action_.current() == ActionState::Effect::Ball) reach = tree_paw_reach(frame * 2);
        }
        main_art_.draw(cr, pet_.position, pose, direction, frame, christmas_, reach, action_.current());
    }

    // Interactive action visuals (ball, food bowl, purring hearts) sit on
    // top of the cat but below the speech bubble.
    if (!singing() && action_.active()) draw_action(cr);

    // Speech bubble on top of everything else.
    if (bubble_.active()) {
        bubble_.draw(cr, pet_.position.x, pet_.position.y);
    }
}

std::string App::handle_request(const std::string& req) {
    using namespace std::chrono;
    const auto& persona = UserPersona::active();

    if (req == "pet:toggle") {
        pet_visible_ = !pet_visible_;
        choir_ = ChoirPose::Off;
        cursor_->set_visible(pet_visible_);
        if (pet_visible_) update_season();
        else { tree_grab_.reset(); sound_.stop(); next_meow_ = {}; }
        update_input();
        overlay_.schedule_redraw();
        return pet_visible_ ? "visible" : "hidden";
    }
    if (req == "pet:quit") {
        if (quit_at_) return "quitting";
        const std::string bye = "Goodbye" + std::string(persona.honorific()) + "!";
        notifier_.notify("aymm", "🐈 " + bye, "low");
        say(bye, std::chrono::milliseconds(2500));
        quit_at_ = PomodoroTimer::Clock::now() + seconds(2);
        return "quitting";
    }
    if (req == "pet:status") {
        return std::string(persona.greeting()) + " — pet="
             + (pet_visible_ ? "visible" : "hidden")
             + " state=" + (singing() ? "singing" : std::string(PetStateMachine::state_name(pet_.fsm.state())));
    }
    if (req == "pomodoro:start")  { pomodoro_.start();  return "ok"; }
    if (req == "pomodoro:pause")  { pomodoro_.pause();  return "ok"; }
    if (req == "pomodoro:resume") { pomodoro_.resume(); return "ok"; }
    if (req == "pomodoro:stop")   { pomodoro_.stop();   return "ok"; }
    if (req == "pomodoro:skip")   { pomodoro_.skip();   return "ok"; }
    if (req == "pomodoro:toggle") { pomodoro_.toggle(); return "ok"; }
    if (req == "pomodoro:status") {
        const auto rem = pomodoro_.remaining(PomodoroTimer::Clock::now());
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s %02ld:%02ld",
            std::string(PomodoroTimer::phase_name(pomodoro_.phase())).c_str(),
            rem.count() / 60, rem.count() % 60);
        return buf;
    }
    if (req == "waybar-status") return waybar_json(pomodoro_, pet_visible_);
    return "error: unknown request";
}

void App::draw_action(cairo_t* cr) {
    const auto now = ActionState::Clock::now();
    const double p = action_.progress(now);
    constexpr double kPi = 3.14159265358979323846;

    cairo_save(cr);
    switch (action_.current()) {
        case ActionState::Effect::Ball: {
            // Yarn ball — cream-colored sphere with thin lines wrapping
            // around it to suggest a wound thread.
            const double bx = action_.prop_x;
            const double by = action_.prop_y;
            // Drop shadow
            cairo_set_source_rgba(cr, 0, 0, 0, 0.25);
            cairo_save(cr);
            cairo_translate(cr, bx, by + 11);
            cairo_scale(cr, 1.0, 0.35);
            cairo_arc(cr, 0, 0, 12, 0, 2 * kPi);
            cairo_restore(cr);
            cairo_fill(cr);
            // Yarn body
            cairo_set_source_rgba(cr, 0.96, 0.85, 0.62, 1.0);
            cairo_arc(cr, bx, by, 12, 0, 2 * kPi);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 0.55, 0.40, 0.20, 0.85);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
            // Wrapping threads — a few curved strokes across the ball.
            cairo_set_source_rgba(cr, 0.70, 0.50, 0.25, 0.85);
            cairo_set_line_width(cr, 0.7);
            // Clip strokes to ball circle.
            cairo_save(cr);
            cairo_arc(cr, bx, by, 11.5, 0, 2 * kPi);
            cairo_clip(cr);
            for (int i = -2; i <= 2; ++i) {
                cairo_save(cr);
                cairo_translate(cr, bx, by);
                cairo_rotate(cr, i * 0.45);
                cairo_move_to(cr, -14, -3 + i * 1.2);
                cairo_curve_to(cr, -4, 0 + i, 4, 1 + i, 14, -3 + i * 1.2);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
            for (int i = -2; i <= 2; ++i) {
                cairo_save(cr);
                cairo_translate(cr, bx, by);
                cairo_rotate(cr, kPi / 2 + i * 0.45);
                cairo_move_to(cr, -14, -3 + i * 1.2);
                cairo_curve_to(cr, -4, 0 + i, 4, 1 + i, 14, -3 + i * 1.2);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
            cairo_restore(cr);
            // Tiny loose end coming off the ball.
            cairo_set_source_rgba(cr, 0.70, 0.50, 0.25, 0.95);
            cairo_set_line_width(cr, 1.1);
            cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
            cairo_move_to(cr, bx + 11, by - 6);
            cairo_curve_to(cr, bx + 17, by - 10, bx + 19, by - 4, bx + 16, by + 1);
            cairo_stroke(cr);
            break;
        }
        case ActionState::Effect::Food: {
            // Brown bowl positioned in front of the cat, heaped with food.
            const double bx = action_.prop_x;
            const double by = action_.prop_y;
            // Drop shadow
            cairo_set_source_rgba(cr, 0, 0, 0, 0.25);
            cairo_save(cr);
            cairo_translate(cr, bx, by + 6);
            cairo_scale(cr, 1.0, 0.35);
            cairo_arc(cr, 0, 0, 24, 0, 2 * kPi);
            cairo_restore(cr);
            cairo_fill(cr);
            // Bowl back rim (top of bowl, behind food)
            cairo_set_source_rgba(cr, 0.42, 0.26, 0.12, 1.0);
            cairo_save(cr);
            cairo_translate(cr, bx, by - 3);
            cairo_scale(cr, 1.0, 0.4);
            cairo_arc(cr, 0, 0, 22, kPi, 2 * kPi);
            cairo_restore(cr);
            cairo_fill(cr);
            // Heaped food: a dome of chunks above the bowl rim.
            const double food_colors[3][3] = {
                { 0.78, 0.50, 0.22 },
                { 0.85, 0.58, 0.28 },
                { 0.62, 0.36, 0.16 },
            };
            // Sketch a mound of food using overlapping circles.
            const struct { double dx, dy, r; int c; } chunks[] = {
                {  -14,  -3, 3.0, 0 }, {  -9,  -5, 3.2, 1 }, {  -4,  -6, 3.0, 2 },
                {    1,  -7, 3.4, 0 }, {   6,  -6, 3.1, 1 }, {  10,  -4, 3.0, 2 },
                {   14,  -3, 2.8, 0 }, {  -11,   0, 3.1, 2 }, {  -5,  -2, 3.0, 1 },
                {    0,  -3, 3.0, 0 }, {   5,  -2, 2.9, 2 }, {  11,   0, 3.0, 1 },
            };
            for (auto& c : chunks) {
                cairo_set_source_rgba(cr, food_colors[c.c][0], food_colors[c.c][1],
                                      food_colors[c.c][2], 1.0);
                cairo_arc(cr, bx + c.dx, by + c.dy, c.r, 0, 2 * kPi);
                cairo_fill(cr);
            }
            // Bowl front rim (in front of food, with rim shine)
            cairo_pattern_t* g = cairo_pattern_create_linear(0, by, 0, by + 10);
            cairo_pattern_add_color_stop_rgb(g, 0.0, 0.72, 0.48, 0.20);
            cairo_pattern_add_color_stop_rgb(g, 1.0, 0.40, 0.24, 0.10);
            cairo_save(cr);
            cairo_translate(cr, bx, by);
            cairo_scale(cr, 1.0, 0.55);
            cairo_arc(cr, 0, 0, 22, 0, kPi);
            cairo_restore(cr);
            cairo_set_source(cr, g);
            cairo_fill_preserve(cr);
            cairo_pattern_destroy(g);
            cairo_set_source_rgba(cr, 0.28, 0.18, 0.08, 0.9);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
            // Rim highlight on the front lip
            cairo_set_source_rgba(cr, 0.95, 0.85, 0.65, 0.5);
            cairo_set_line_width(cr, 0.5);
            cairo_save(cr);
            cairo_translate(cr, bx, by);
            cairo_scale(cr, 1.0, 0.55);
            cairo_arc(cr, 0, 0, 21, 0.2, kPi - 0.2);
            cairo_restore(cr);
            cairo_stroke(cr);
            break;
        }
        case ActionState::Effect::Scratch: {
            // Wooden scratching post with sisal-rope wrap. Vertical column
            // standing on a square base, set in front of the cat.
            const double px = action_.prop_x;
            const double py = action_.prop_y;
            // Base (rectangular)
            cairo_set_source_rgba(cr, 0, 0, 0, 0.25);
            cairo_rectangle(cr, px - 14, py + 26, 28, 4);
            cairo_fill(cr);
            cairo_set_source_rgba(cr, 0.45, 0.28, 0.15, 1.0);
            cairo_rectangle(cr, px - 14, py + 20, 28, 8);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 0.25, 0.15, 0.06, 0.9);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
            // Post column wrapped in sisal — beige cylinder with horizontal
            // stripes for the rope coils.
            const double post_top = py - 35;
            const double post_bot = py + 20;
            const double post_w = 12;
            cairo_set_source_rgba(cr, 0.85, 0.68, 0.40, 1.0);
            cairo_rectangle(cr, px - post_w / 2, post_top, post_w, post_bot - post_top);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 0.55, 0.40, 0.20, 0.9);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);
            // Horizontal rope coils across the post.
            cairo_set_source_rgba(cr, 0.55, 0.40, 0.20, 0.7);
            cairo_set_line_width(cr, 0.55);
            for (double y = post_top + 2; y < post_bot - 1; y += 3) {
                cairo_move_to(cr, px - post_w / 2 + 0.5, y);
                cairo_line_to(cr, px + post_w / 2 - 0.5, y);
                cairo_stroke(cr);
            }
            // Top cap — small flat disc.
            cairo_set_source_rgba(cr, 0.55, 0.35, 0.18, 1.0);
            cairo_save(cr);
            cairo_translate(cr, px, post_top);
            cairo_scale(cr, 1.0, 0.3);
            cairo_arc(cr, 0, 0, post_w / 2 + 2, 0, 2 * kPi);
            cairo_restore(cr);
            cairo_fill(cr);
            // Tiny claw marks on the post (animate position with progress).
            const double mark_y = post_top + 10 + p * 30.0;
            cairo_set_source_rgba(cr, 0.40, 0.25, 0.10, 0.9);
            cairo_set_line_width(cr, 0.7);
            cairo_move_to(cr, px - 4, mark_y);     cairo_line_to(cr, px - 1, mark_y + 6);
            cairo_move_to(cr, px,     mark_y - 1); cairo_line_to(cr, px + 3, mark_y + 5);
            cairo_move_to(cr, px + 4, mark_y);     cairo_line_to(cr, px + 7, mark_y + 6);
            cairo_stroke(cr);
            break;
        }
        case ActionState::Effect::Purr: {
            // Three pink hearts floating up + slightly to the side.
            auto path_heart = [&](double cx, double cy, double r) {
                cairo_new_sub_path(cr);
                cairo_arc(cr, cx - r * 0.55, cy - r * 0.30, r * 0.65, 0, 2 * kPi);
                cairo_new_sub_path(cr);
                cairo_arc(cr, cx + r * 0.55, cy - r * 0.30, r * 0.65, 0, 2 * kPi);
                cairo_new_sub_path(cr);
                cairo_move_to(cr, cx - r * 0.95, cy);
                cairo_line_to(cr, cx + r * 0.95, cy);
                cairo_line_to(cr, cx,            cy + r * 1.25);
                cairo_close_path(cr);
            };
            for (int i = 0; i < 3; ++i) {
                const double phase = p + i * 0.33;
                const double t = phase - std::floor(phase);  // 0..1 each cycle
                const double drift_x = std::sin((p + i) * 2.5) * 12.0 + (i - 1) * 8.0;
                const double y_off   = -20.0 - t * 50.0;
                const double a       = std::max(0.0, 1.0 - t);
                const double size    = 4.0 + t * 1.5;
                cairo_set_source_rgba(cr, 0.94, 0.40, 0.55, a);
                path_heart(pet_.position.x + drift_x, pet_.position.y + y_off, size);
                cairo_fill(cr);
            }
            break;
        }
        default: break;
    }
    cairo_restore(cr);
    (void)p;
}

} // namespace aymm
