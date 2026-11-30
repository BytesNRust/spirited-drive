#!/bin/sh
# A card colour changed again and again (the colour box dragged, a hex number typed) does not read the car's files each time on the UI thread (owner, 2026-11-30: the colour picker
# froze Studio; the project may be on a network or synced folder, where each open is slow). A Diablo exported from the game's files, with its first colour shown; tests/io_count.c
# counts the main thread's opens in a run with one change and in a run with five. Then the card is saved and the colour is the last one set.
# usage: editor_ui_io_paint.sh EDITOR IO_COUNT_DYLIB ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
dylib=$2 orig=$3 data=$4
[ "$(uname)" = Darwin ] || { echo "skip: DYLD_INSERT_LIBRARIES is macOS"; exit 77; }
MAX_MORE=40   # what four more changes may open: the watches' looks of the longer run; reading the car's files again is over a hundred a change

printf '#!/bin/sh\nexit 0\n' > "$work/tnfs" && chmod +x "$work/tnfs"
"$editor" --export-car LDiabl --into "$work/cars" --cd "$orig" --port-data "$data" --game "$work/tnfs" --frames 1 >"$work/log" 2>&1 || { fail "Export original car: $(cat "$work/log")"; exit 1; }
cp -R "$work/cars/ldiabl" "$work/kit1"
cp -R "$work/cars/ldiabl" "$work/kit5"

opens() {   # opens KIT STEPS
    DYLD_INSERT_LIBRARIES=$dylib TNFS_IO_COUNT_OUT=$work/$1.io "$editor" "$work/$1" --game "$work/tnfs" --cd "$orig" --port-data "$data" --user "$work/u" --window 1280x800 --paint 1 \
        --frames 8 --steps "$2" >"$work/$1.log" 2>&1 || fail "the run on $1: $(cat "$work/$1.log")"
    sed -n 's/^io: open \([0-9]*\) .*/\1/p' "$work/$1.io"
}
wait=poll-wait:1
one=$(opens kit1 "paint-rgb:0,40,20,30,$wait,$wait,$wait,$wait,$wait,save,paint-print")
five=$(opens kit5 "paint-rgb:0,40,20,30,$wait,paint-rgb:0,80,20,30,$wait,paint-rgb:0,120,20,30,$wait,paint-rgb:0,160,20,30,$wait,paint-rgb:0,200,20,30,$wait,save,paint-print")
[ -n "$one" ] && [ -n "$five" ] || { fail "the counter wrote nothing (is the dylib in front of the editor?)"; exit 1; }
echo "opens on the UI thread: one colour change $one, five $five"
[ $((five - one)) -le "$MAX_MORE" ] || fail "four more colour changes opened $((five - one)) more files: the car's files are read again at each"
grep -q "^paints: .* #c8141e" "$work/kit5.log" || fail "the card does not have the last colour set: $(grep '^paints:' "$work/kit5.log")"

exit $failures
