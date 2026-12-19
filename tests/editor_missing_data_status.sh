#!/bin/sh
# Studio started with no game data folder (an installed app whose game data is not found) says so on the status line: which folder it looked for, and File > Settings...
# A start that has the data says nothing of the kind.
# usage: editor_missing_data_status.sh EDITOR
set -u
editor=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
mkdir -p "$work/repo/data/track_light" "$work/repo/data/car_masks" "$work/tmp" "$work/ws" "$work/ws2"
export TMPDIR="$work/tmp/"
cd "$work/tmp" || exit 1   # not the source tree: a data/ in the working folder is found as the game's
bare() { "$editor" --game "$work/none/tnfs" --user "$work/u" --workspace "$work/ws" --port-data "" --light-dir "" --window 1280x800 "$@"; }
out=$(bare --frames 6 --steps print-workspace 2>&1)
echo "$out" | grep -q "game data folder not found" || fail "no word about the missing game data folder: $out"
echo "$out" | grep -q "$work/none/data" || fail "the status does not name the folder looked for: $out"
echo "$out" | grep -q "File > Settings" || fail "the status does not point to File > Settings: $out"
out=$("$editor" --user "$work/u2" --workspace "$work/ws2" --port-data "$work/repo/data" --light-dir "$work/repo/data" --window 1280x800 --frames 6 --steps print-workspace 2>&1)
echo "$out" | grep -q "game data folder not found" && fail "a start with the data says it is missing: $out"
[ "$failures" -eq 0 ] && echo "editor_missing_data_status: ok"
exit "$failures"
