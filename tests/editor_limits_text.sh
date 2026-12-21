#!/bin/sh
# A track's limits are part of the Problems panel: the points bar and the length on top, then a line per rule broken, each wrapped inside the panel;
# there is no Limits panel, and a layout kept from when there was one still loads, with Problems where it was.
# usage: editor_limits_text.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/loop" --user "$work/u" --game no-game --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
out=$("$editor" "$work/loop" --user "$work/u" --game no-game --window 1280x800 --frames 6 \
    --steps click:5,drag:5,40,0,click:6,drag:6,70,0,click:7,drag:7,80,0,click:8,drag:8,70,0,click:9,drag:9,40,0,ui-rect:limits_points,ui-rect:limits_warning,print-panels 2>&1) \
    || fail "the curve: $out"
# the Problems panel is the bottom left one, 405 pixels wide: the line ends inside it and takes more than one row
echo "$out" | awk '$1 == "ui" && $2 == "rect:" && $3 == "limits_warning" { seen = 1; if ($4 + $6 > 405 || $7 < 20) bad = 1 } END { exit !(seen && !bad) }' \
    || fail "a limits warning is cut at the panel's edge: $(echo "$out" | grep '^ui rect' || echo "$out")"

echo "$out" | awk '$1 == "ui" && $2 == "rect:" && $3 == "limits_points" { bar = $5 } $1 == "ui" && $2 == "rect:" && $3 == "limits_warning" { line = $5 } END { exit !(bar != "" && line != "" && bar + 0 < line + 0) }' \
    || fail "the points bar is not above the rule lines: $(echo "$out" | grep '^ui rect' || echo "$out")"
echo "$out" | grep -qE '^panel [0-9]+: Limits:' && fail "there is still a Limits panel: $(echo "$out" | grep '^panel')"

# a layout kept from before the Problems window: it names Limits only, and Problems takes its place in the dock
ini="$work/u/track-editor.ini"
grep -q '^\[Window\]\[Problems\]' "$ini" || fail "the layout names no Problems window: $(cat "$ini")"
sed 's/^\[Window\]\[Problems\]$/[Window][Limits]/' "$ini" > "$work/old.ini" && cp "$work/old.ini" "$ini"
dock_of() { awk -v w="[Window][$1]" '$0 == w { on = 1; next } /^\[/ { on = 0 } on && /^DockId=/ { sub(/,.*/, ""); print; exit }' "$ini"; }
dock=$(dock_of Limits)
"$editor" "$work/loop" --user "$work/u" --game no-game --window 1280x800 --frames 6 >"$work/log" 2>&1 || fail "the old layout: $(cat "$work/log")"
[ -n "$dock" ] && [ "$(dock_of Problems)" = "$dock" ] || fail "Problems is not where Limits was ($dock): '$(dock_of Problems)' in $(cat "$ini")"

exit $failures
