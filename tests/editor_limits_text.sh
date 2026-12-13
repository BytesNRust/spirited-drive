#!/bin/sh
# The Limits panel's warnings, as a user with a sharp curve reads them: each line wraps inside the panel, none is cut at its right edge.
# usage: editor_limits_text.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/loop" --user "$work/u" --game no-game --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
out=$("$editor" "$work/loop" --user "$work/u" --game no-game --window 1280x800 --frames 6 \
    --steps click:5,drag:5,40,0,click:6,drag:6,70,0,click:7,drag:7,80,0,click:8,drag:8,70,0,click:9,drag:9,40,0,ui-rect:limits_warning 2>&1) \
    || fail "the curve: $out"
# the Limits panel is the bottom left one, 405 pixels wide: the line ends inside it and takes more than one row
echo "$out" | awk '$1 == "ui" && $2 == "rect:" && $3 == "limits_warning" { seen = 1; if ($4 + $6 > 405 || $7 < 20) bad = 1 } END { exit !(seen && !bad) }' \
    || fail "a Limits warning is cut at the panel's edge: $(echo "$out" | grep '^ui rect' || echo "$out")"

exit $failures
