#!/usr/bin/env bash
# Run in a private Sway session. --measure defaults to one 1080p output.
set -euo pipefail
app=$(realpath "$1")
work=$(mktemp -d)
pet=
compositor=
cleanup() {
    for pid in "$pet" "$compositor"; do
        if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    done
    rm -rf -- "$work"
}
trap cleanup EXIT
export XDG_RUNTIME_DIR="$work" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
export XDG_DATA_HOME="$work/data" XDG_STATE_HOME="$work/state"
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_HEADLESS_OUTPUTS="${AYMM_TEST_OUTPUTS:-1}" WLR_LIBINPUT_NO_DEVICES=1
unset SWAYSOCK HYPRLAND_INSTANCE_SIGNATURE DISPLAY WAYLAND_DISPLAY
width=${AYMM_TEST_WIDTH:-1920}
height=${AYMM_TEST_HEIGHT:-1080}
printf '%s\n' "output * mode ${width}x${height}" 'xwayland disable' > "$work/sway.conf"
sway -c "$work/sway.conf" > "$work/sway.log" 2>&1 &
compositor=$!
for ((i=0; i<100; i++)); do
    for socket in "$work"/wayland-*; do
        if [[ -S $socket ]]; then export WAYLAND_DISPLAY=${socket##*/}; break 2; fi
    done
    sleep 0.05
done
if [[ -z ${WAYLAND_DISPLAY:-} ]]; then cat "$work/sway.log" >&2; exit 1; fi
sway_sockets=("$work"/sway-ipc.*.sock)
swaymsg -s "${sway_sockets[0]}" -t get_outputs --raw |
    jq -e --argjson count "$WLR_HEADLESS_OUTPUTS" --argjson width "$width" --argjson height "$height" \
        'length == $count and all(.[]; .current_mode.width == $width and .current_mode.height == $height)' >/dev/null
if [[ ${2:-} != --measure ]] && command -v grim >/dev/null; then
    grim -t ppm "$work/empty.ppm"
fi
printf '%s\n' 'cursor_source=null' 'pomodoro_show_notifications=0' "cat_count=${AYMM_TEST_CATS:-1}" > "$work/pet.conf"
"$app" --config "$work/pet.conf" > "$work/pet.log" 2>&1 &
pet=$!
for ((i=0; i<100; i++)); do
    if "$app" status > /dev/null 2>&1; then break; fi
    sleep 0.05
done
"$app" status | grep -q 'pet=visible' || { cat "$work/pet.log" >&2; exit 1; }
measure() {
    local ticks_before ticks_after rss hz
    hz=$(getconf CLK_TCK)
    ticks_before=$(awk '{print $14+$15}' "/proc/$pet/stat")
    sleep 10
    ticks_after=$(awk '{print $14+$15}' "/proc/$pet/stat")
    rss=$(awk '/^VmRSS:/ { print $2 }' "/proc/$pet/status")
    awk -v mode="$1" -v ticks="$((ticks_after-ticks_before))" -v hz="$hz" -v rss="$rss" \
        'BEGIN {printf "%s: CPU %.2f%% of one core, RSS %.2f MiB\n", mode, 10*ticks/hz, rss/1024}'
}
if [[ ${2:-} == --measure ]]; then
    sleep 6
    measure visible
    "$app" toggle >/dev/null
    sleep 1
    measure hidden
    exit 0
fi
if [[ -f $work/empty.ppm ]]; then
    sleep 0.3
    grim -t ppm "$work/visible.ppm"
    if cmp -s "$work/empty.ppm" "$work/visible.ppm"; then echo 'pet did not appear' >&2; exit 1; fi
fi
[[ $("$app" toggle) == hidden ]]
if [[ -f $work/empty.ppm ]]; then
    sleep 0.3
    grim -t ppm "$work/hidden.ppm"
    cmp "$work/empty.ppm" "$work/hidden.ppm"
fi
[[ $("$app" toggle) == visible ]]
if [[ -f $work/empty.ppm ]]; then
    sleep 0.3
    grim -t ppm "$work/restored.ppm"
    if cmp -s "$work/empty.ppm" "$work/restored.ppm"; then echo 'pet did not reappear' >&2; exit 1; fi
fi
for step in 'start focus' 'pause paused' 'resume focus' 'skip break' 'stop stopped'; do
    read -r command phase <<< "$step"
    "$app" pomodoro "$command" > /dev/null
    "$app" waybar-status | jq -e --arg phase "$phase" '.class == $phase' > /dev/null
done
[[ $("$app" quit) == quitting ]]
for ((i=0; i<100; i++)); do
    if ! kill -0 "$pet" 2>/dev/null; then break; fi
    sleep 0.05
done
if kill -0 "$pet" 2>/dev/null; then echo 'daemon still running after quit' >&2; exit 1; fi
wait "$pet"
pet=
[[ ! -e "$work/aymm/control.sock" ]]
"$app" waybar-status | jq -e '.class == "stopped" and .percentage == 0' >/dev/null
