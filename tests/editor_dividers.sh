#!/bin/sh
# The line between two docked panels is easy to take: a drag that starts 5 pixels above the Distance strip's top edge still moves it.
# usage: editor_dividers.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
"$editor" "$work/track" --user "$work/u" --window 1280x800 --frames 6 --save >"$work/log" 2>&1 || fail "New track: $(cat "$work/log")"
"$editor" "$work/track" --user "$work/u" --window 1280x800 --frames 12 --steps strip,print-strip,strip-grab:5,-120,print-strip >"$work/log" 2>&1 || fail "the grab: $(cat "$work/log")"
sed -n 's/^strip: \([0-9]*\) .*/\1/p' "$work/log" >"$work/heights"
{ read -r before; read -r after; } <"$work/heights"
[ "${after:-0}" -gt "${before:-0}" ] || fail "the strip's line taken 5 pixels above it did not move: $before -> $after"
exit $failures
