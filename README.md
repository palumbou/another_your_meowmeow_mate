# Another Your MeowMeow Mate

> **Available languages**: [English (current)](README.md) | [Italiano](README.it.md)

A Wayland-native desktop pet that chases your cursor —
inspired by oneko, with no X11/XWayland in the stack.

```
                 ╱╲___╱╲
                ( -    - )       chase: cursor
                 |  ⌒  |         layer:  overlay
                 ╰─────╯         pomodoro: optional
```

## Version 0.2.0

Cursor tracking now also works on KDE Plasma 6, GNOME Shell with the
bundled extension, Wayfire and Sway with the required protocols.
When upgrading, set `cursor_source=auto` and check the
[requirements for your desktop](#compositor-support).

The cat chases the cursor, sits and swishes its tail, and curls
up in a pink basket to sleep. A single cat is white. Set `cat_count` to
2–5 to add companions. Each chooses where to walk, when to play and
when to nap. At startup each group member gets a distinct coat drawn
from six colors, including white and black. The example configuration
in `examples/aymm.conf` starts three cats.

From **November 15 through January 6 inclusive**, the cats wear Santa hats
and a lit tree appears at the bottom centre of the primary display.
**Hold the left mouse button and drag** to move it for the rest of the
session. Then **right-click the tree** and listen for a surprise! 🎄
A hint for curious ears… it takes two mouse buttons to get the cats to sing.
They sit down where they are and move their mouths in time with each meow.
When the song ends, each cat goes back to its own activities.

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

Global pointer tracking depends on the compositor. With `cursor_source=auto`,
aymm selects a source for the current session. On GNOME the
[bundled extension](#enable-the-gnome-extension) also handles drawing and clicks.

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
| NixOS    | `nix develop` (uses the flake), or `nix-shell -p cmake pkg-config wayland wayland-protocols wayland-scanner glib cairo pango gcc` |
| Fedora   | `sudo dnf install cmake make gcc-c++ pkgconf-pkg-config wayland-devel wayland-protocols-devel glib2-devel cairo-devel pango-devel` |
| Arch / CachyOS | `sudo pacman -S --needed base-devel cmake pkgconf wayland wayland-protocols glib2 cairo pango` |
| Debian / Ubuntu | `sudo apt install build-essential cmake pkg-config libwayland-dev wayland-protocols libwayland-bin libglib2.0-dev libcairo2-dev libpango1.0-dev` |

The new Wayland integrations in 0.2.0 were tested in virtual sessions
on NixOS x86_64. The tests on Fedora 45, Ubuntu 26.10 and 26.04 LTS,
Debian 13, Arch Linux and CachyOS apply to 0.1.7.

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
cursor_source=auto
cat_count=3
sound_enabled=true
meow_min_seconds=20
meow_max_seconds=45
behavior=cursor_chase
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

Set `cursor_source=auto` in your configuration, including older files that
specify `cursor_source=hyprland`. The startup log identifies the active source.

| Wayland session | How cursor tracking works |
|---|---|
| Hyprland | Native IPC socket |
| KDE Plasma 6 | Temporary KWin script over D-Bus, loaded automatically |
| GNOME Shell | The bundled extension is required for both rendering and tracking |
| Sway and compatible compositors | Position events from `ext-image-copy-capture-v1` when supported by both the build and the compositor |
| Wayfire 0.10.1 | Requires the `ipc` and `ipc-rules` plugins and `WAYFIRE_SOCKET` |
| niri 26.04 and other layer-shell-only sessions | Pets, clicks and Pomodoro work. Automatic global tracking is unavailable |

### Enable the GNOME extension

From the repository root, copy both files as your GNOME session user.
For an installed build, replace `integrations/gnome` with
`<prefix>/share/aymm/gnome/aymm@palumbou.github.io`.

```sh
dest="${XDG_DATA_HOME:-$HOME/.local/share}/gnome-shell/extensions/aymm@palumbou.github.io"
install -Dm644 -t "$dest" integrations/gnome/extension.js integrations/gnome/metadata.json
```

Log out and back in, then run these commands.

```sh
gnome-extensions enable aymm@palumbou.github.io
./build/aymm -c examples/aymm.conf
```

The extension displays the cats above windows and shares the pointer position
with the connected process. Run `gnome-extensions disable aymm@palumbou.github.io`
to remove the overlay. To keep the pets visible with tracking disabled, set
`cursor_source=null`.

See the [cursor provider guide](docs/cursor-providers.md) for session
requirements and limitations.

## Layout

```
src/
  app/            App.cpp, Config.cpp        run loop + config parser
  wayland/        OverlaySurface, GnomeOverlay   layer-shell, Cairo, GNOME Shell
  cursor/         Hyprland, KWin, Wayfire, evdev, null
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
