#!/bin/sh
# Objects beside an own track's road, in the window, headless: the step "Edges and scenery"; a click on the plan places nothing until "Place by clicking" is
# ticked; placed objects are saved, copied, removed, and Build writes them into the piece.
# usage: editor_scenery_window.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
step="ui-click:step_Edges and scenery,layout-settled:30"

objects() { grep -o '"node"' "$work/p/trace.json" | wc -l | tr -d ' '; }

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,plan-click:12,200,save" >"$work/log" 2>&1 || fail "a click, not ticked: $(cat "$work/log")"
[ "$(objects)" = 0 ] || fail "a click placed an object with Place by clicking off: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_place,plan-click:12,200,plan-click:-40,600,save" >"$work/log" 2>&1 || fail "placing: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "two clicks did not place two objects: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_copy,save" >"$work/log" 2>&1 || fail "Copy: $(cat "$work/log")"
[ "$(objects)" = 3 ] || fail "Copy did not add the third: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_remove,save,build" >"$work/log" 2>&1 || fail "Remove and Build: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "Remove did not take one: $(cat "$work/p/trace.json")"
grep -q '^build: built ' "$work/log" || fail "Build of a track with objects: $(cat "$work/log")"

# an object on a road point is drawn over the point's square: the only object is chosen, so its dot (viewport.cpp SELECTED, no point selected) is in the picture
python3 - "$work/p/trace.json" <<'PY'
import json, sys
t = json.load(open(sys.argv[1]))
t["version"] = 7   # the objects' list is read from version 7
t["scenery"] = [{"node": 0, "side_m": 0, "height_m": 0, "turn_deg": 0, "picture": 0}]
json.dump(t, open(sys.argv[1], "w"))
PY
"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step" --shot "$work/on.png" >"$work/log" 2>&1 || fail "the picture: $(cat "$work/log")"
python3 -I - "$(dirname "$0")/../tools" "$work/on.png" <<'PY' || fail "the object on a road point is hidden under the point's square"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2]).convert("RGB")
dot = bytes((255, 220, 0))
n = sum(1 for row in pic._rows for x in range(0, len(row), 3) if row[x:x + 3] == dot)
print("pixels of the object's dot:", n)
sys.exit(0 if n >= 20 else 1)
PY
exit "$failures"
