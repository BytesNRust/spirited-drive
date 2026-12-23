#!/bin/sh
# A replay with the police's notice up: the controls' strip keeps its own colours (the picture is fitted to the race's palette, not the palette to the picture).
# usage: replay_police.sh TNFS ORIGINAL_DIR
set -u
tnfs=$1
orig=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy TNFS_NO_SEND=1

[ -f "$orig/SIMDATA/MISC/CY1.TRI" ] || { echo "skip: no CY1.TRI"; exit 77; }

replay() {   # NAME NOTICE
    mkdir -p "$work/$1"
    echo "profile=stock" > "$work/$1/port.cfg"
    TNFS_REPLAY_AT=200 TNFS_NOTICE=$2 timeout -k 5 200 "$tnfs" --data "$orig" --user "$work/$1" --drive CY1 --racers 2 --type 1 --node 600 \
        --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" || { echo "FAIL: $1 did not race: $(tail -3 "$work/err")" >&2; exit 1; }
    # the strip: the frame's last 32 rows of 640 pixels
    tail -c $((640 * 32 * 3)) "$work/$1.ppm" > "$work/$1.strip"
}

# "1o": the notice comes and goes before the frame, so both runs render the same frames and the director holds the same camera
replay gone 1o
replay warning 1
if cmp -s "$work/gone.ppm" "$work/warning.ppm"; then echo "FAIL: the notice drew nothing" >&2; exit 1; fi
cmp -s "$work/gone.strip" "$work/warning.strip" || { echo "FAIL: the replay controls changed with the notice up" >&2; exit 1; }
