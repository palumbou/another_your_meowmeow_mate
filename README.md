# Another Your MeowMeow Mate

> **Available languages**: [English (current)](README.md) | [Italiano](README.it.md)

A Wayland-native desktop pet that chases your cursor under Hyprland —
inspired by oneko, with no X11/XWayland in the stack.

```
                 ╱╲___╱╲
                ( -    - )       chase: cursor
                 |  ⌒  |         layer:  overlay
                 ╰─────╯         pomodoro: optional
```

## Status

The cat chases the cursor on Hyprland, sits and swishes its tail, and curls
up in a pink basket to sleep. A single cat is white. Set `cat_count` to
2–5 to add companions. Each chooses where to walk, when to play and
when to nap. At startup each group member gets a distinct coat drawn
from six colors, including white and black. The example configuration
in `examples/aymm.conf` starts three cats.

From **November 15 through January 6 inclusive**, the cats wear Santa hats
and a lit tree appears at the bottom centre of the primary display.
**Hold the left mouse button and drag** to move it for the rest of the
session. Then **right-click the tree** and listen for a surprise! 🎄

Six baubles swing from the branch tips. Leave the pointer still for five
seconds and the main cat will pick a lower bauble to bat with its paw.
Near a screen edge it picks the side with room to play. During Pomodoro
focus the cats rest, the lights hold steady and the baubles stop swinging.
The season follows local time even across midnight.

By default the group meows once every **20–45 seconds**. Adjust the interval
with `meow_min_seconds` and `meow_max_seconds`. The music and the ElevenLabs
meows play offline through `pw-play` (PipeWire) or `paplay` (PulseAudio).
Set `sound_enabled=false` to mute them. You can still drag the tree.

The `feature/queen-bianca-mode` branch personalizes greetings and Pomodoro
messages for the Linux account `bianca`. The cats are the same as on `master`.
To build Bianca, clone this branch and follow the build instructions.

```sh
git clone --single-branch --branch feature/queen-bianca-mode https://github.com/palumbou/another_your_meowmeow_mate.git aymm-bianca
cd aymm-bianca
```

Custom PNG packs keep their own artwork for the main cat.

## Why a Wayland-native pet

Existing oneko forks (e.g. [IreneKnapp/oneko](https://github.com/IreneKnapp/oneko),
[glreno/oneko](https://github.com/glreno/oneko)) target X11 directly,
and the Java port also goes through XWayland on modern Linux. aymm is
built on top of `wlr-layer-shell-unstable-v1` and `wayland-client`, so
it composites as a real Wayland overlay layer with no X server involved.
The architecture is inspired by
[furudbat/wayland-vpets](https://github.com/furudbat/wayland-vpets)
(C++/CMake, layer-shell, Cairo).

The interesting Wayland constraint is that **cursor position is never
broadcast to arbitrary clients**, so the chase loop needs an out-of-band
source. aymm abstracts that behind `CursorProvider`. The default backend
talks to Hyprland's IPC socket (no `hyprctl` fork). See
[docs/cursor-providers.md](docs/cursor-providers.md).

## Build

### Quick build (any distro with the deps installed)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/aymm --version
```

Required system packages:

| Distro   | Command |
|----------|---------|
| NixOS    | `nix develop` (uses the flake), or `nix-shell -p cmake pkg-config wayland wayland-protocols wayland-scanner cairo pango gcc` |
| Fedora   | `sudo dnf install cmake make gcc-c++ pkgconf-pkg-config wayland-devel wayland-protocols-devel cairo-devel pango-devel` |
| Arch / CachyOS | `sudo pacman -S --needed base-devel cmake pkgconf wayland wayland-protocols cairo pango` |
| Debian / Ubuntu | `sudo apt install build-essential cmake pkg-config libwayland-dev wayland-protocols libwayland-bin libcairo2-dev libpango1.0-dev` |

The x86_64 test matrix for 0.1.7 covers Fedora 45, Ubuntu 26.10 and 26.04 LTS,
Debian 13, Arch Linux, CachyOS and NixOS 26.11. For cursor tracking use a
**Hyprland** session. GNOME without layer-shell cannot display the cat.

For PipeWire audio install `pipewire-utils` on Fedora, `pipewire-bin` on Debian
and Ubuntu or `pipewire-audio` on Arch and CachyOS. The Nix package includes
`pw-play`. PulseAudio users can use `paplay` instead.

### Nix

On NixOS use the flake to install the application together with its runtime dependencies.

Two equivalent options on NixOS / nix-enabled systems:

```sh
# Flake (recommended)
nix build .#aymm          # build
nix run  .#aymm           # run
nix develop               # dev shell with all build deps

# Plain shell.nix (no flake required)
nix-shell                 # picks up shell.nix from the project root
```

## Configure

By default `aymm` looks for `$XDG_CONFIG_HOME/aymm/aymm.conf` (typically
`~/.config/aymm/aymm.conf`). The shipped `examples/aymm.conf` is a fully
documented template — drop it in that location and edit, or point `aymm`
at any path with `-c` / `--config`:

```sh
aymm -c examples/aymm.conf            # try the example without copying
aymm --config /etc/aymm/site.conf     # site-wide config
aymm --config=~/aymm.conf             # = form is also accepted
```

The example file covers all options, including these settings.

```ini
animation_name=default
cat_count=3
sound_enabled=true
meow_min_seconds=20
meow_max_seconds=45
behavior=cursor_chase
cursor_source=hyprland
movement_speed=8
idle_distance=24
overlay_layer=overlay
monitor=auto

enable_pomodoro=1
pomodoro_study_minutes=25
pomodoro_break_minutes=5
```

Sprite sheets are optional — the procedural cat is the default. To
swap in your own art, drop a PNG into `assets/sprites/default/` (next
to `sheet.conf`) and set `sprite_dir=` in your config to that path. See
[docs/sprite-format.md](docs/sprite-format.md) and
[assets/sprites/default/README.md](assets/sprites/default/README.md).

## Hyprland autostart

For Hyprland 0.57, copy the [Lua example](examples/hyprland-autostart.lua) into `~/.config/hypr/hyprland.lua`. The pet starts at the next login. Installations using Hyprlang can use the [legacy example](examples/hyprland-autostart.conf).

## Pomodoro

Run a session in one command (no daemon needed up front):

```sh
aymm --pomodoro                                       # use the defaults
aymm --pomodoro --study-minutes 50 --break-minutes 10 # custom durations
aymm --pomodoro --focus-corner top-left               # park in top-left
```

Or control an already-running daemon:

```sh
aymm pomodoro start         # start a focus session
aymm pomodoro pause
aymm pomodoro resume
aymm pomodoro skip          # jump to next phase
aymm pomodoro stop
aymm pomodoro status        # human-readable
```

CLI flags override the matching config keys:

| Flag                                 | Config key                              |
|--------------------------------------|------------------------------------------|
| `--study-minutes N`                  | `pomodoro_study_minutes`                 |
| `--break-minutes N`                  | `pomodoro_break_minutes`                 |
| `--long-break-minutes N`             | `pomodoro_long_break_minutes`            |
| `--sessions-before-long-break N`     | `pomodoro_sessions_before_long_break`    |
| `--focus-corner C`                   | `pomodoro_focus_corner`                  |

Phases reported in CLI / Waybar JSON: `focus`, `break`, `long_break`,
`paused`, `stopped`. During focus the pet sleeps in its basket in the
configured corner; during break it wakes up and chases the cursor again.

## Waybar module

```jsonc
"custom/aymm": {
  "format": "{}",
  "return-type": "json",
  "interval": 1,
  "exec": "aymm waybar-status",
  "on-click":        "aymm pomodoro toggle",
  "on-click-right":  "aymm toggle",
  "on-click-middle": "aymm quit"
}
```

Output payload:

```json
{ "text": "🐈 24:12", "tooltip": "Pomodoro: focus session — 24:12 remaining",
  "class": "focus", "percentage": 80 }
```

If no daemon is running, `aymm waybar-status` emits a valid `stopped`
payload so Waybar stays happy.

## CLI summary

```
aymm [run]                Start the pet daemon (default).
aymm toggle               Show/hide on a running daemon.
aymm quit                 Tell the running daemon to exit.
aymm status               Human-readable status.
aymm waybar-status        Single-shot Waybar JSON.
aymm pomodoro <cmd>       start | pause | resume | stop | skip | toggle | status
```

The CLI talks to the daemon over an AF_UNIX socket at
`$XDG_RUNTIME_DIR/aymm/control.sock`.

## Compositor support

| Compositor                | Cursor chase | Notes                                                                                                            |
|---------------------------|--------------|------------------------------------------------------------------------------------------------------------------|
| Hyprland                  | ✅ works      | uses `hyprctl cursorpos` over the IPC socket — no permissions needed                                             |
| KDE Plasma 6 / KWin       | ❌ no         | KWin uses libinput which `EVIOCGRAB`s the input devices exclusively, so aymm's evdev reads return zero events. The cat still **renders** in the basket; it just can't follow the mouse. There is no public KDE API for cursor position. |
| sway / generic wlroots    | ⚠️ depends on evdev  | layer-shell renders fine; `evdev` works *if* the compositor's input backend doesn't grab exclusively (libinput does, so most wlroots compositors hit the same KDE issue). The Hyprland-style IPC is not exposed.                |
| GNOME / Mutter            | ❌ no overlay | Mutter does **not** expose `wlr-layer-shell` — aymm exits at startup with `compositor missing required globals`. The cat never appears. Install a wlroots compositor (Hyprland, sway) to use aymm. |

**Practical advice on Fedora**: install Hyprland (`sudo dnf install hyprland`)
and log into a Hyprland session for the chase loop. KDE Plasma is supported
to the extent that the cat is drawn correctly, but the chase loop is a
Wayland-stack-level limitation we can't work around without compositor-side
changes.

## Limits & non-goals

- **No keystroke logging.** The evdev backend whitelists `EV_REL`/`EV_ABS`
  only — never key codes. See [docs/cursor-providers.md](docs/cursor-providers.md).

## Layout

```
src/
  app/            App.cpp, Config.cpp        run loop + config parser
  wayland/        OverlaySurface.cpp         layer-shell + wl_shm + Cairo
  cursor/         HyprlandCursorProvider     IPC socket, NullCursorProvider, evdev stub
  pet/            Pet, PetStateMachine,      neko-style FSM + behaviors
                  CursorChaseBehavior,
                  PomodoroBehavior
  animation/      SpriteSheet, Animation     PNG loader + (state,direction)→frames
  pomodoro/       PomodoroTimer              pure timer
  waybar/         WaybarStatus               JSON formatter
  persona/        UserPersona                greetings and Pomodoro messages
  cli/            Cli, ControlSocket         argv parser + AF_UNIX daemon channel
```

## License

[CC BY-NC 4.0](LICENSE) — Creative Commons Attribution-NonCommercial 4.0
International. Use, share, and remix for non-commercial purposes with
attribution. For commercial use please get in touch first.

The XML for `wlr-layer-shell-unstable-v1` is vendored under the same
permissive (MIT-like) license as the upstream wlr-protocols.
