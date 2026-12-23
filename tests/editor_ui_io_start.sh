#!/bin/sh
# The UI thread does no file work per frame at rest on the start screen either (our rule 2026-11-22: the game and the workspace may be on a network or synced folder): a workspace with
# one project, the status bar saying where the game is. tests/io_count.c counts open / fopen, opendir and stat made by the main thread; a short run (20 frames) and a long one (120)
# differ by what 100 frames at rest cost.
# usage: editor_ui_io_start.sh EDITOR IO_COUNT_DYLIB
set -u
editor=$1 dylib=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
export TNFS_NO_SEND=1 TNFS_STUDIO_PREFS="$work/prefs" HOME="$work/home"
MAX_TOTAL=30 MAX_OPEN=8
fail() { echo "FAIL: $*" >&2; exit 1; }
[ "$(uname)" = Darwin ] || { echo "skip: DYLD_INSERT_LIBRARIES is macOS"; exit 77; }
mkdir -p "$work/ws/cars/one" "$work/user" "$work/prefs" "$work/home"
printf 'name=One\n' > "$work/ws/cars/one/mod.ini"
printf '#!/bin/sh\nexit 0\n' > "$work/game"
chmod +x "$work/game"
count() {   # count FRAMES -> "open dir stat"
    DYLD_INSERT_LIBRARIES=$dylib TNFS_IO_COUNT_OUT=$work/out.$1 "$editor" --game "$work/game" --workspace "$work/ws" --user "$work/user" --frames "$1" >"$work/log.$1" 2>&1 || fail "the run of $1 frames: $(tail -3 "$work/log.$1")"
    sed -n 's/^io: open \([0-9]*\) dir \([0-9]*\) stat \([0-9]*\)$/\1 \2 \3/p' "$work/out.$1"
}
set -- $(count 20); a_open=$1 a_dir=$2 a_stat=$3
set -- $(count 120); b_open=$1 b_dir=$2 b_stat=$3
[ -n "${a_open:-}" ] && [ -n "${b_open:-}" ] || fail "the counter wrote nothing (is the dylib in front of the editor?)"
open=$((b_open - a_open)) dir=$((b_dir - a_dir)) stat=$((b_stat - a_stat))
total=$((open + dir + stat))
echo "100 frames at rest: open $open, opendir $dir, stat $stat (total $total; limits $MAX_TOTAL and $MAX_OPEN opens)"
[ "$total" -le "$MAX_TOTAL" ] && [ "$open" -le "$MAX_OPEN" ] || fail "the start screen did file work per frame at rest: open $open, opendir $dir, stat $stat in 100 frames"
echo "editor_ui_io_start: ok"
