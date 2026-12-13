# Pointer tracking on Wayland

[English](cursor-providers.md) · [Italiano](cursor-providers.it.md)

Use `cursor_source=auto` in `~/.config/aymm/aymm.conf`. Older examples may
still force `hyprland`. Look for `aymm: cursor provider = …` in the startup
log. The chase rate defaults to `cursor_poll_hz=30`.

## How the source is selected

Core Wayland sends pointer events to the focused surface. To follow the
pointer across the desktop aymm looks for an additional interface.

- **GNOME Shell**. When layer-shell is missing, the
  [extension](../README.md#enable-the-gnome-extension) displays small Cairo
  tiles, intercepts clicks only in interactive areas and sends changed pointer
  coordinates to its connected client over the session bus. Use `monitor=auto`
  for all monitors. Pets stay above windows regardless of `overlay_layer`.
  Disabling the extension ends the pet session.
- **Hyprland** (`hyprland`). Reads `cursorpos` over the IPC socket found via
  `HYPRLAND_INSTANCE_SIGNATURE`, without launching `hyprctl`.
- **KDE Plasma 6** (`kwin`). With KDE in `XDG_CURRENT_DESKTOP` or
  `KDE_FULL_SESSION`, aymm loads a temporary script in KWin that watches
  [workspace.cursorPos](https://develop.kde.org/docs/plasma/kwin/api/).
  The file is removed after startup. Hiding the cat or quitting unloads the
  script. If the process crashes, the script checks every five seconds whether
  its client still exists. KWin scripting must be accessible on the session
  bus. When scripting is blocked the pets can still appear.
- **Wayfire** (`wayfire`). The `WAYFIRE_SOCKET` endpoint must support
  [window-rules/get_cursor_position](https://github.com/WayfireWM/wayfire/blob/master/plugins/ipc-rules/ipc-rules.cpp).
  On Wayfire 0.10.1 check that `ipc` and `ipc-rules` are active.
- **Sway and compatible compositors** (`wlroots`). Requires layer-shell,
  `ext-image-capture-source-v1` and
  [ext-image-copy-capture-v1](https://wayland.app/protocols/ext-image-copy-capture-v1)
  with cursor position events. The build looks for the protocol XML files
  in `wayland-protocols`. Each output maps pointer pixels to logical coordinates.
  No desktop or cursor image is requested. Tracking is unavailable if the
  compositor never sends position events.

## Manual settings and limitations

To force one source, use its name in parentheses. Set `cursor_source=null`
to disable tracking while keeping animations, the tree and Pomodoro available.
With `behavior=idle`, the main cat stays put.

niri 26.04 and other layer-shell-only sessions lack an automatic global
position source. Users who already have input device access may select
`cursor_source=evdev` explicitly. It integrates relative X/Y deltas from the
center of the screen. Acceleration, touchpads and monitor changes can cause
drift. Automatic detection never opens `/dev/input`. Run aymm as the user
who owns the graphical session.
