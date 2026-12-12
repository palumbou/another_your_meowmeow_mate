# How to test aymm

> **Available languages**: [English (current)](testing.md) | [Italiano](testing.it.md)


This page covers three things:

1. Quick smoke tests that don't need a Wayland session at all.
2. The full visual test under Hyprland (cursor chase + multi-monitor +
   notifications).
3. What's in the prebuilt tarballs and on which systems they actually run.

Run the regression suite from the source directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

With Sway, Bash, jq and dbus-run-session available at configure and test time, CTest starts a private virtual desktop to exercise visibility, Pomodoro, Waybar and shutdown. With grim on PATH it also compares the pixels before and after hiding the cat. To measure the daemon on a virtual 1920×1080 output, run:

```sh
dbus-run-session -- bash tests/headless.sh build/aymm --measure
```

The Wayland test in CTest starts two monitors side by side. With `grim` it
checks that the cat appears on just one monitor at startup, including when
the compositor reports logical positions through `xdg-output`.

## 1. Smoke tests (no Hyprland required)

These work in a plain shell on any Linux:

```sh
./build/aymm --version
./build/aymm --help
./build/aymm waybar-status        # JSON, even with no daemon
```

Expected:
- `--version` prints `aymm <version>+<hash> (<commit-date>)`
- `waybar-status` prints valid JSON ending in `"percentage":0`
- With the daemon stopped, the tooltip reads `Pomodoro: stopped`. Only
  the `feature/queen-bianca-mode` variant shows `Queen's Pomodoro: stopped`
  for the effective account `bianca`. Check the name with `id -un`.

Generate the pose sheet, seasonal scenes and a walk cycle in both directions.

```sh
cmake --build build --target render_test
./build/render_test --poses build/cat-poses.png
./build/render_test --scenes build/scenes.png
./build/render_test --walk build/walk.png
```

The `christmas_calendar` test checks that the theme starts at local midnight
on November 15 and ends at local midnight on January 7.
The walk sheet shows all eight frames of a stride. To measure a group
on two virtual 4K outputs:

```sh
AYMM_TEST_CATS=3 AYMM_TEST_OUTPUTS=2 AYMM_TEST_WIDTH=3840 AYMM_TEST_HEIGHT=2160 \
  dbus-run-session -- bash tests/headless.sh build/aymm --measure
```

## 2. Full test under Hyprland

You need a running Hyprland session. aymm expects:

- `$HYPRLAND_INSTANCE_SIGNATURE` set in the environment (Hyprland sets it
  automatically inside its session).
- The IPC socket at
  `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`.

### 2.1 Start the daemon

From a terminal *inside* the Hyprland session, **as your normal user**
(not via `sudo` or `su -`, which strip Wayland env vars):

```sh
./build/aymm -c examples/aymm.conf
```

The example starts three cats with different coats. Move the mouse to
watch the main cat walk. The others move, rest and play independently.
During the holiday season, leave the pointer still for five seconds.
Check that the main cat faces a lower bauble and only the one
it touches swings more widely. It may change sides after a nap. Move
the pointer to interrupt play. Find the tree at the bottom centre of the
primary display. Drag it to an edge with the left button. Check that the cat
can still reach a bauble. Right-click the tree for *Jingle Bells* and the
main cat for its activities. Outside focus sessions, expect a meow every
20–45 seconds. With `sound_enabled=false` dragging still works silently.

If you have **multiple monitors**, drag the cursor across to a secondary
output: the pet should appear on the monitor where the cursor is and
disappear from the one it just left. This validates the multi-output
overlay.

If you see nothing or get a stderr error, see
[cursor-providers.md](cursor-providers.md) for the diagnostic flow —
the most common cause is running the binary as root (env vars
stripped) or outside a Wayland session.

### 2.2 Drive the daemon from another terminal

Open a second terminal (also as your user, inside the Wayland session) and:

```sh
./build/aymm status              # human-readable
./build/aymm toggle              # show/hide pet
./build/aymm pomodoro start      # focus session
./build/aymm pomodoro status     # 'focus 24:59' or similar
./build/aymm pomodoro skip       # jump to break — should fire a notification
./build/aymm pomodoro stop
./build/aymm quit                # daemon exits, cat waves goodbye
```

`pomodoro skip` is the fastest way to verify the **notification path**:
it triggers an immediate phase transition, which fires
`notify-send -u normal -a aymm ...`. Make sure you have a notification
daemon running (`mako`, `swaync`, `dunst`, …) and that `notify-send` is
on `$PATH`. The cat also displays an on-screen speech bubble for the
same events.

### 2.3 Validate the Waybar JSON live

While the daemon is running:

```sh
./build/aymm pomodoro start
./build/aymm waybar-status        # talks to the daemon now
# {"text":"🐈 24:58","tooltip":"Pomodoro: focus session — 24:58 remaining","class":"focus","percentage":0}
```

Drop `examples/waybar-module.jsonc` into your Waybar config and reload
Waybar (`pkill -SIGUSR2 waybar`). The module should now show the live
timer; left-click toggles Pomodoro, right-click toggles the pet,
middle-click quits the daemon.

### 2.4 Hyprland autostart

For Hyprland 0.57, copy the [Lua example](../examples/hyprland-autostart.lua) into `~/.config/hypr/hyprland.lua`. The pet starts at the next login. Installations using Hyprlang can use the [legacy example](../examples/hyprland-autostart.conf).

### 2.5 Custom sprite sheet (optional)

The procedural cat is the default. To use your own art, drop a PNG into
`share/aymm/sprites/default/` (next to `sheet.conf`), edit `image=` to
match the file name, and set `sprite_dir=...` in your config (or pass
`--config` pointing at it). See
[sprite-format.md](sprite-format.md) for the manifest reference.

## 3. Check an extracted package

Run the tests as an ordinary user from the source directory. Set `prefix`
to the extracted directory containing `bin/aymm`. On NixOS follow
`INSTALL.txt` and use `prefix=./result`. For a custom installation, set
`-DCMAKE_INSTALL_PREFIX=/path` at configure time. The systemd user unit
uses this path.

```sh
prefix=/path/to/unpacked/usr
"$prefix/bin/aymm" --version
AYMM_TEST_CATS=3 AYMM_TEST_OUTPUTS=2 dbus-run-session -- bash tests/headless.sh "$prefix/bin/aymm"
```

The test requires Sway with `swaymsg`, Bash, jq and `dbus-run-session`.
With `grim` it also checks the pixels of the virtual desktop. A temporary
stand-in for `pw-play` verifies that the application locates a meow and
requests playback. Follow section 2 to test audio output and cursor
tracking on Hyprland.

## 4. Compositor compatibility matrix

| Compositor               | Layer-shell overlay | Cursor chase                       |
|--------------------------|---------------------|------------------------------------|
| Hyprland                 | ✅                   | ✅ via Hyprland IPC                 |
| KDE Plasma 6 (KWin)      | ✅                   | ❌ libinput `EVIOCGRAB` exclusivity |
| sway / wlroots generic   | ✅                   | ⚠️ libinput grab, same as KDE       |
| GNOME Shell (Mutter)     | ❌ no wlr-layer-shell | ❌ overlay never opens              |

The **cat renders** anywhere `wlr-layer-shell` is supported, which means
Hyprland, sway, Wayfire, KDE Plasma 6 and most wlroots-based
compositors. **GNOME's Mutter does NOT expose `wlr-layer-shell`** — aymm
fails to bind the global at startup and prints
`compositor missing required globals (compositor/shm/wlr-layer-shell)`.
No cat on GNOME until either Mutter adopts the protocol or aymm gains
an `xdg-toplevel` fallback mode (not planned for v0.1.x).

The chase loop additionally needs a way to read the cursor position —
that works on Hyprland out of the box, and is blocked on every other
compositor by libinput's exclusive grab. On Fedora/Ubuntu the practical
advice is to install Hyprland (`sudo dnf install hyprland` /
`sudo apt install hyprland`) for the chase to actually work.
