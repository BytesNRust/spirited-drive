#!/bin/sh
# A track from the Studio to the game, the happy path a user takes: a new project, a point added and saved, an edit undone and redone with
# the window's unsaved mark following, Build, Install into the player's folder, and Test drive (the Drive window's button): the game runs on
# the piece from a scratch player folder and names it in its log. Needs the game's files (original/).
# usage: editor_e2e_track.sh EDITOR TNFS ORIGINAL_DIR [PART]: part a is the loop project's path (new, edits, the window, Build, Install,
# Test drive), b the other projects (the panels' marks, Problems, heights, the profile, a point too near), all (the default) both
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no game files in $orig"; exit 77; }
part=${4:-all}
case $part in all | a | b) ;; *) echo "FAIL: part $part is not a, b or all" >&2; exit 1 ;; esac
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
player="$work/player"
mkdir -p "$player" && echo "profile=restomod" > "$player/port.cfg"   # the profile that loads mods
points() { python3 -c "import json, sys; print(len(json.load(open(sys.argv[1]))['points']))" "$work/loop/trace.json"; }

if [ "$part" != b ]; then
# 1. New project
"$editor" "$work/loop" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
[ -f "$work/loop/trace.json" ] || { fail "New project: no trace.json"; exit "$failures"; }
first=$(points)

# 2. A point added, then saved
"$editor" "$work/loop" --user "$player" --frames 2 --edit --save >"$work/log" 2>&1 || fail "a point added and saved: $(cat "$work/log")"
[ "$(points)" -eq $((first + 1)) ] || fail "the point added is not in trace.json ($first points before, $(points) after)"

# 2b. Edit, undo, redo, save: the window's title has the unsaved mark after an edit, not after its undo, again after the redo, not after
# Save, and again after an undo past the save; trace.json has what was saved
before=$(points)
"$editor" "$work/loop" --user "$player" --frames 2 --steps title,edit,title,undo,title,redo,title,save,title,undo,title >"$work/log" 2>&1 \
    || fail "edit, undo, redo, save: $(cat "$work/log")"
grep '^title: ' "$work/log" | sed 's/^title: Spirited Drive Studio .* loop/loop/' > "$work/titles"
printf 'loop\nloop *\nloop\nloop *\nloop\nloop *\n' | cmp -s - "$work/titles" || fail "the unsaved mark in the title: $(tr '\n' '|' < "$work/titles")"
[ "$(points)" -eq $((before + 1)) ] || fail "Save after a redo did not write the point redone ($before points before, $(points) after)"
fi

if [ "$part" != a ]; then
# 2b2. The same, as the panels say it: the Project panel's line has the unsaved mark after an edit, not after its undo, and the Edit menu names what Undo takes back and what Redo
# puts back ("Undo: Add point 14", "Redo: Add point 14"), plain "Undo" and "Redo" when there is nothing to go to (the ui-rect waits for the frame that draws the change)
"$editor" "$work/marks" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (marks): $(cat "$work/log")"
"$editor" "$work/marks" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Project,print-project,ui-focus:Points,key:N,ui-focus:Project,print-project,ui-click:menu_edit,print-edit,key:Escape,undo,ui-rect:undo,print-project,ui-click:menu_edit,print-edit,key:Escape,redo,ui-rect:undo,print-project,save,ui-rect:undo,print-project,ui-click:menu_edit,print-edit,key:Escape \
    >"$work/log" 2>&1 || fail "the unsaved mark and the Edit menu's labels: $(cat "$work/log")"
grep -E '^(project|edit menu): ' "$work/log" | sed -E 's/point [0-9]+/point N/' > "$work/marks_seen"
printf 'project: marks  internal name EDIT\nproject: marks *  internal name EDIT\nedit menu: Undo: Add point N | Redo\nproject: marks  internal name EDIT\nedit menu: Undo | Redo: Add point N\nproject: marks *  internal name EDIT\nproject: marks  internal name EDIT\nedit menu: Undo: Add point N | Redo\n' | cmp -s - "$work/marks_seen" \
    || fail "the Project panel's mark or the Edit menu's labels: $(tr '\n' '|' < "$work/marks_seen")"
fi

if [ "$part" != b ]; then
# 2c. The window, as a user: N adds a point at the end; a click takes point 2 and a drag moves it along the road, one step to undo (the undo gives back the
# point exactly); Del removes it and an undo brings it back; a road key's width set as the Points window sets it (8 m at point 1) and a bank cell of the Road profile (5 degrees
# at point 3), saved
"$editor" "$work/loop" --user "$player" --window 1280x960 --frames 2 --steps print,key:N,print,click:2,drag:2,0,-5,print,undo,print,redo,print,key:Delete,print,undo,print,width:1,8,bank:3,5,save \
    >"$work/log" 2>&1 || fail "the window's edits: $(cat "$work/log")"
grep '^points: ' "$work/log" > "$work/prints"
line() { sed -n "${1}p" "$work/prints"; }
count() { line "$1" | cut -d' ' -f2; }
[ "$(sed -n '$=' "$work/prints")" = 7 ] || fail "not every print came: $(cat "$work/prints")"
[ "$(count 2)" -eq $(($(count 1) + 1)) ] || fail "N did not add a point: $(line 1) / $(line 2)"
[ "$(line 3)" != "$(line 2)" ] || fail "the drag did not move point 2: $(line 3)"
[ "$(line 4)" = "$(line 2)" ] || fail "one undo did not take the whole drag back: $(line 2) / $(line 4)"
[ "$(line 5)" = "$(line 3)" ] || fail "redo did not give the drag back: $(line 3) / $(line 5)"
[ "$(count 6)" -eq $(($(count 5) - 1)) ] || fail "Del did not remove the point taken: $(line 5) / $(line 6)"
[ "$(line 7)" = "$(line 5)" ] || fail "undo did not bring the removed point back: $(line 5) / $(line 7)"
python3 -c "import json, sys; k = json.load(open(sys.argv[1])).get('keys', []); sys.exit(0 if any(x.get('point') == 1 and x.get('width_m') == 8.0 for x in k) else 1)" \
    "$work/loop/trace.json" || fail "the width set on point 1 is not in trace.json: $(cat "$work/loop/trace.json")"
python3 -c "import json, sys; k = json.load(open(sys.argv[1])).get('keys', []); sys.exit(0 if any(x.get('point') == 3 and x.get('bank_deg') == 5.0 for x in k) else 1)" \
    "$work/loop/trace.json" || fail "the bank set on point 3 is not in trace.json: $(cat "$work/loop/trace.json")"

# 2c0. Repeat stretch and Cut stretch on a run of points: the run is laid once more (or taken out again) with the object beside it, the objects further on move with their road
"$editor" "$work/stretch" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (stretch): $(cat "$work/log")"
python3 - "$work/stretch/trace.json" <<'PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
d["version"] = max(d.get("version", 1), 7)
d["scenery"] = [{"node": 30, "side_m": 8, "picture": 0}, {"node": 100, "side_m": -8, "picture": 0}]
json.dump(d, open(p, "w"))
PY
cp "$work/stretch/trace.json" "$work/stretch.was"
"$editor" "$work/stretch" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Points,print,click:1,shift-click:3,ui-click:repeat_stretch,print,save >"$work/log" 2>&1 || fail "Repeat stretch: $(cat "$work/log")"
cp "$work/stretch/trace.json" "$work/stretch.repeated"
"$editor" "$work/stretch" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Points,click:3,shift-click:5,ui-click:cut_stretch,print,save >"$work/log2" 2>&1 || fail "Cut stretch: $(cat "$work/log2")"
python3 - "$work/stretch.was" "$work/stretch.repeated" "$work/stretch/trace.json" <<'PY' || fail "Repeat stretch then Cut stretch: points or objects wrong"
import json, sys
was, rep, cut = (json.load(open(p)) for p in sys.argv[1:])
nodes = lambda d: sorted(o["node"] for o in d.get("scenery", []))
xy = lambda d: [(round(q[0] if isinstance(q, list) else q["x"], 1), round(q[1] if isinstance(q, list) else q["z"], 1)) for q in d["points"]]
ok = len(rep["points"]) == len(was["points"]) + 2 and xy(rep)[:4] == xy(was)[:4]
r = nodes(rep)
ok = ok and len(r) == 3 and r[0] == 30 and r[1] - r[0] == r[2] - 100 > 0   # node 30 is in the run: a copy one stretch on, and node 100 moved as far
ok = ok and xy(cut) == xy(was) and nodes(cut) == nodes(was)
if not ok:
    print(len(was["points"]), len(rep["points"]), len(cut["points"]), nodes(was), nodes(rep), nodes(cut))
sys.exit(0 if ok else 1)
PY

# 2c0b. A road holds 2400 points: Repeat stretch and Paste that would pass that change nothing (the saved road would not open again)
"$editor" "$work/full" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (full): $(cat "$work/log")"
python3 - "$work/full/trace.json" <<'PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
q = d["points"][0]
d["points"] = [[0, i * 4.0] if isinstance(q, list) else dict(q, x=0, z=i * 4.0) for i in range(2399)]
json.dump(d, open(p, "w"))
PY
"$editor" "$work/full" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Points,row:0,shift-row:2,ui-click:repeat_stretch,status,print >"$work/log" 2>&1 || fail "A full road: $(tail -c 300 "$work/log")"
grep -q '^points: 2399 ' "$work/log" || fail "Repeat stretch made a road past 2400 points: $(grep '^points: ' "$work/log" | cut -d' ' -f2)"
grep -q 'at most 2400 points' "$work/log" || fail "the limit is not said: $(grep '^status' "$work/log")"
# Paste the same: the step is refused (nothing to print after it)
"$editor" "$work/full" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Points,row:0,shift-row:2,copy,paste >"$work/log" 2>&1 && fail "Paste made a road past 2400 points"

# 2c1. A greyed button says why when the pointer is on it (ui-tip prints what it showed): Insert and Remove with no point taken, Mirror L/R, Mirror F/B and Reverse on points with
# a gap between them, Install before any Build; the same buttons enabled say nothing (Build, and Install once Build has made the package); the reasons for a running install
# (Build and Install while the game installs) are not walked: the installer finishes within a frame or two of the click, too fast for a pointer to arrive
tipper="$work/tipper"
mkdir -p "$tipper" && echo "profile=restomod" > "$tipper/port.cfg"
"$editor" "$work/loop" --user "$tipper" --game "$tnfs" --window 1280x960 --frames 2 --steps ui-focus:Points,ui-tip:points_insert,ui-tip:points_remove,click:0,ui-tip:points_insert,ui-tip:points_remove,cmd-click:2,ui-tip:mirror_lr,ui-tip:mirror_fb,ui-tip:reverse,click:0,shift-click:1,ui-tip:mirror_lr,ui-tip:mirror_fb,ui-tip:reverse,ui-click:deliver,ui-tip:track_install,build,ui-tip:track_install,ui-tip:track_build \
    >"$work/log" 2>&1 || fail "the reasons on greyed buttons: $(cat "$work/log")"
grep '^ui tip: ' "$work/log" | sed 's/^ui tip: //' > "$work/tips"
tip() { sed -n "${1}p" "$work/tips"; }
[ "$(sed -n '$=' "$work/tips")" = 13 ] || fail "not every ui-tip came: $(cat "$work/tips")"
n=0
for want in "points_insert: Select a point first" "points_remove: Select a point first" "points_insert: none" "points_remove: none" \
    "mirror_lr: Select a run of points without gaps" "mirror_fb: Select a run of points without gaps" "reverse: Select a run of points without gaps" \
    "mirror_lr: none" "mirror_fb: none" "reverse: none" "track_install: Zip first" "track_install: none" "track_build: none"; do
    n=$((n + 1))
    case "$(tip $n)" in "$want"*) ;; *) fail "ui-tip $n: wanted '$want', got '$(tip $n)'" ;; esac
done
fi

if [ "$part" != a ]; then
# 2c1b. Problems at 960x2000 (under the points bar and the rule lines): a red row's long text wraps to the panel (it was cut at the edge: its end, the radius, was lost) and a click on the row still takes the
# Viewport to its node; a curve tighter than the limits makes the rows
"$editor" "$work/redcurve" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (redcurve): $(cat "$work/log")"
"$editor" "$work/redcurve" --user "$work/redcurve-u" --window 960x2000 --frames 2 --steps curve:1,90,15,6,ui-focus:Problems,ui-rect:problem_row0,print-view,ui-click:problem_row0,print-view >"$work/log" 2>&1 \
    || fail "the Problems rows: $(cat "$work/log")"
row_h=$(sed -n 's/^ui rect: problem_row0 [0-9]* [0-9]* [0-9]* \([0-9]*\)$/\1/p' "$work/log")
[ -n "$row_h" ] && [ "$row_h" -ge 40 ] || fail "a red Problems row is not wrapped to the panel (its height is ${row_h:-none} px, a wrapped row is two lines or more): $(grep 'ui rect' "$work/log")"
[ "$(grep -c '^view: ' "$work/log")" -eq 2 ] && [ "$(grep '^view: ' "$work/log" | sort -u | wc -l)" -eq 2 ] || fail "a click on a Problems row did not take the Viewport to its node: $(grep '^view: ' "$work/log" | tr '\n' '|')"
fi

if [ "$part" != b ]; then
# 2c1c. A trackpad has no middle button: the left button dragged with Option held pans the Viewport (the view moves with the pointer, nothing is selected or moved, no step to undo)
"$editor" "$work/loop" --user "$player" --window 1280x960 --frames 2 --steps ui-focus:Points,print-view,pan:60,-40,print-view,print-sel,title >"$work/log" 2>&1 || fail "Option+drag: $(cat "$work/log")"
python3 - "$work/log" <<'PY' || fail "Option+drag did not pan the Viewport, or took a point or made a step: $(grep -E '^(view|selected|title): ' "$work/log" | tr '\n' '|')"
import sys
lines = open(sys.argv[1]).read().split("\n")
views = [[float(x) for x in l.split()[1:]] for l in lines if l.startswith("view: ")]
sel = [l for l in lines if l.startswith("selected: ")]
title = [l for l in lines if l.startswith("title: ")]
(cx0, cz0, s0), (cx1, cz1, s1) = views[0], views[1]
# 60 pixels right and 40 up of the pointer: the world goes with it, so the centre moves 60/scale left and 40/scale down the plan (z is up)
ok = len(views) == 2 and s0 == s1 and abs((cx0 - cx1) * s0 - 60) < 2 and abs((cz0 - cz1) * s0 - 40) < 2
ok = ok and sel == ["selected: none"] and len(title) == 1 and not title[0].rstrip().endswith("*")
sys.exit(0 if ok else 1)
PY
fi

if [ "$part" != a ]; then
# 2c2. Heights (dep95): a height set on points 1 and 2 as the Points window's h cell and the profile set it (a tenth of a metre) is saved as trace.json version 5 with
# [x, z, h] points; put back to 0 the project is saved as it was before heights (no triples)
"$editor" "$work/hill" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (hill): $(cat "$work/log")"
"$editor" "$work/hill" --user "$player" --frames 2 --steps height:1,6,height:2,12.34,save >"$work/log" 2>&1 || fail "heights set in the window: $(cat "$work/log")"
python3 -c "
import json, sys
t = json.load(open(sys.argv[1])); p = t['points']
sys.exit(0 if t['version'] == 5 and len(p[1]) == 3 and p[1][2] == 6.0 and p[2][2] == 12.3 and len(p[0]) == 3 and p[0][2] == 0 else 1)" \
    "$work/hill/trace.json" || fail "the heights are not in trace.json as version 5 triples: $(cat "$work/hill/trace.json")"
"$editor" "$work/hill" --user "$player" --frames 2 --steps height:1,0,height:2,0,save >"$work/log" 2>&1 || fail "heights put back to 0: $(cat "$work/log")"
python3 -c "
import json, sys
t = json.load(open(sys.argv[1]))
sys.exit(0 if t['version'] < 5 and all(len(q) == 2 for q in t['points']) else 1)" \
    "$work/hill/trace.json" || fail "a flat project is not saved as before heights: $(cat "$work/hill/trace.json")"

# 2c3. The profile as a user drags it (dep95): the Distance strip's tab to the front, a press on point 2's mark, a move 24 pixels up, a release: the height has
# changed (up is higher), it is one step to undo (the undo gives the height back exactly) and a redo gives the drag back
"$editor" "$work/hill2" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (hill2): $(cat "$work/log")"
"$editor" "$work/hill2" --user "$player" --window 1280x800 --frames 2 --steps height:2,10,strip,strip-size:370,print-height:2,profile-drag:2,-24,print-height:2,undo,print-height:2,redo,print-height:2 \
    >"$work/log" 2>&1 || fail "the profile's drag: $(cat "$work/log")"
grep '^height: 2 ' "$work/log" | cut -d' ' -f3 > "$work/heights"
[ "$(sed -n '$=' "$work/heights")" = 4 ] || fail "not every height came: $(cat "$work/heights")"
h() { sed -n "${1}p" "$work/heights"; }
[ "$(h 1)" = 10.0 ] || fail "the start height is not 10: $(h 1)"
awk -v a="$(h 1)" -v b="$(h 2)" 'BEGIN { exit !(b > a) }' || fail "dragging the mark up did not raise the height: $(h 1) -> $(h 2)"
[ "$(h 3)" = "$(h 1)" ] || fail "one undo did not give the height back: $(h 1) / $(h 3)"
[ "$(h 4)" = "$(h 2)" ] || fail "redo did not give the drag back: $(h 2) / $(h 4)"

# 2c4. The same drag with Shift held (fine): the height moves up, but a tenth as far as the plain drag did (a tenth of a metre is its step, so: less than a fifth)
"$editor" "$work/hill2" --user "$player" --window 1280x800 --frames 2 --steps height:2,10,strip,strip-size:370,profile-fine:2,-24,print-height:2 >"$work/log" 2>&1 || fail "the profile's fine drag: $(cat "$work/log")"
fine=$(grep '^height: 2 ' "$work/log" | cut -d' ' -f3)
awk -v a="$(h 1)" -v b="$(h 2)" -v f="$fine" 'BEGIN { exit !(f > a && (f - a) * 5 < (b - a)) }' || fail "the fine drag did not move the height a tenth as far: plain $(h 1) -> $(h 2), fine -> $fine"

# 2c5. Insert point here (the strip's button): with no place clicked it says so; after a click on the profile between points 2 and 3 it puts a point there, on the
# curve (a height between theirs), selected
"$editor" "$work/hill2" --user "$player" --window 1280x800 --frames 2 --steps height:3,12,strip,strip-size:370,insert-here,status,profile-click:2,30,insert-here,status,print-sel,print-height:3,print-height:2,print-height:4 >"$work/log" 2>&1 \
    || fail "Insert point here: $(cat "$work/log")"
grep -q "^status: click a place on the profile between two points first" "$work/log" || fail "Insert point here with no place clicked did not say so: $(grep '^status' "$work/log")"
grep -q "^status: point inserted at the clicked place" "$work/log" || fail "Insert point here did not put a point in: $(grep '^status' "$work/log")"
grep -qx "selected: 3" "$work/log" || fail "the inserted point is not the one selected: $(grep '^selected' "$work/log")"
awk '/^height: 2 /{a=$3} /^height: 3 /{m=$3} /^height: 4 /{b=$3} END { exit !(m > a && m < b) }' "$work/log" || fail "the inserted point is not on the curve between its neighbours: $(grep '^height' "$work/log")"

# 2c6. The Slope block over a run of points (dep95 step 10): points 1 to 3 selected as the Points table does, 5 % with no easing: they climb 0, 5 and 10 m from point 1's
# height and point 4 (the road after it, kept) goes up with point 3; an undo gives it all back in one step; a grade over the generator's limit is refused
"$editor" "$work/hill2" --user "$player" --window 1280x800 --frames 2 --steps row:1,shift-row:3,slope:5,0,0,1,print-height:1,print-height:2,print-height:3,print-height:4,status,undo,print-height:3,print-height:4,slope:100,0,0,1,status,print-height:3 >"$work/log" 2>&1 \
    || fail "the Slope block: $(cat "$work/log")"
awk '/^height: /{ n++; h[n] = $3 } END { exit !(n == 7 && h[1] == 0 && h[2] > 4 && h[2] < 5.1 && (h[3] - 2 * h[2]) < 0.15 && (h[3] - 2 * h[2]) > -0.15 && h[4] == h[3] && h[5] == 0 && h[6] == 0 && h[7] == 0) }' "$work/log" \
    || fail "the slope did not climb point 2 and 3 along 5 % (points 100 m apart along the curve: a little under 5 and 10 m) with the road after it kept, nor undo in one step, nor refuse 100 %: $(grep '^height' "$work/log")"
grep -q "^status: slope made: rises " "$work/log" || fail "the slope did not say what it made: $(grep '^status' "$work/log")"
grep -q "^status: slope: .*segment.* over 65 %: not made" "$work/log" || fail "a slope over the grade limit was not refused with its words: $(grep '^status' "$work/log")"

# 2c7. The Distance strip's height (the splitter under the Viewport): about 120 px on a first run, dragged by its top border, remembered in the ini, and never under 90 px nor
# so tall that the Viewport goes under 90
splitu="$work/split-user"
"$editor" "$work/hill2" --user "$splitu" --window 1280x800 --frames 12 --steps strip,print-strip,strip-split:-120,print-strip >"$work/log" 2>&1 || fail "the strip's splitter: $(cat "$work/log")"
awk '/^strip: /{ n++; h[n] = $2 } END { exit !(n == 2 && h[1] >= 110 && h[1] <= 130 && h[2] >= h[1] + 100 && h[2] <= h[1] + 140) }' "$work/log" || fail "the strip is not about 120 px high at first, nor 120 px higher after its top border was dragged up 120: $(grep '^strip' "$work/log")"
awk '/^strip: /{ n++; p[n] = $4 } END { exit !(n == 2 && p[1] >= 80 && p[2] >= p[1]) }' "$work/log" || fail "the strip's curve is under 80 px high at the first-run height (the (?) takes a row, or the curve is fixed and cut): $(grep '^strip' "$work/log")"
second=$(grep '^strip: ' "$work/log" | tail -1 | cut -d' ' -f2)
"$editor" "$work/hill2" --user "$splitu" --window 1280x800 --frames 10 --steps strip,print-strip >"$work/log" 2>&1 || fail "the strip's height after a restart: $(cat "$work/log")"
[ "$(grep '^strip: ' "$work/log" | cut -d' ' -f2)" = "$second" ] || fail "the strip's height was not remembered: $second then $(grep '^strip' "$work/log")"
"$editor" "$work/hill2" --user "$splitu" --window 1280x800 --frames 16 --steps strip,strip-split:900,print-strip,strip-split:-2000,print-strip >"$work/log" 2>&1 || fail "the strip's limits: $(cat "$work/log")"
awk '/^strip: /{ n++; h[n] = $2 } END { exit !(n == 2 && h[1] >= 89 && h[1] <= 95 && h[2] > 300 && h[2] < 600) }' "$work/log" || fail "the strip was dragged under 90 px or so tall that the Viewport vanished: $(grep '^strip' "$work/log")"

# 2d. A point dragged too near the next (17 m before it, on a new project): the nodes bunch up with no red node; Problems says so in red in
# Build's words before Build, and Build refuses with those words   (960x638: the project bar takes 28 px of the 600, the dock's lines 10 more, and the drag is in pixels)
"$editor" "$work/near" --user "$player" --frames 2 --save >"$work/log" 2>&1 || fail "New project (near): $(cat "$work/log")"
"$editor" "$work/near" --user "$work/near-user" --window 960x638 --frames 2 --steps problems,drag-near:2,3,17,problems,build >"$work/log" 2>&1 \
    || fail "the drag near the next point: $(cat "$work/log")"
[ "$(grep '^problems' "$work/log" | head -1)" = "problems: none" ] || fail "Problems was not clear before the drag: $(grep '^problems' "$work/log")"
refusal=$(sed -n 's/^problems: refusal //p' "$work/log")
case "$refusal" in *"units from the point before"*) ;; *) fail "Problems has no red line for the bunched nodes: $(grep '^problems' "$work/log")" ;; esac
grep -qxF "build: build refused: $refusal" "$work/log" || fail "Build refused with other words than Problems': $(grep '^build' "$work/log") / $refusal"
fi

if [ "$part" != b ]; then
# 3. Build and 4. Install into the player's folder
"$editor" "$work/loop" --user "$player" --frames 2 --build --install --game "$tnfs" >"$work/log" 2>&1 || fail "Build and Install: $(cat "$work/log")"
grep -q "installed loop" "$work/log" || fail "Install does not say it installed the piece: $(cat "$work/log")"
[ -f "$player/mods/loop/mod.ini" ] || fail "the piece is not in the player's mods folder"
python3 - "$work/loop/build/loop.zip" <<'PY' || fail "the built TRI does not have the 8 m and the 5 degrees the keys set (the project's 10 m and no bank elsewhere)"
import struct, sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
d = z.read([n for n in z.namelist() if n.upper().endswith(".TRI")][0])
nodes = (0x1621C - 0x98C) // 36
verge = [d[0x98C + 36 * k] for k in range(nodes) if d[0x98C + 36 * k] != 0]   # byte 0 of each node: the road's half width in 1/8 m
assert min(verge) == 32 and max(verge) == 40, (min(verge), max(verge))
slant = [struct.unpack_from("<h", d, 0x98C + 36 * k + 0x16)[0] for k in range(nodes)]
bank = max(v for v in slant if v < 0x1000)   # +0x16 of each node: the slant, a 14-bit angle (0x4000 a turn); the 5 degrees at its peak
# the bank is on point 3 alone (dep87 part 2): it rises to its 5 degrees there (a node is within a few metres of the point) and is gone at the end
assert round(4.5 * 0x4000 / 360) <= bank <= round(5 * 0x4000 / 360), sorted(set(slant))
assert slant[-1] == 0, slant[-1]
PY

# 5. Test drive: the editor builds, installs into its own scratch folder and runs the game on the piece; the game's log names it (the line is the editor's
# own launch's, printed by it), the game is stopped, and the player's folder is as it was
driver="$work/driver"
mkdir -p "$driver"
"$editor" "$work/loop" --user "$driver" --frames 2 --test-drive --game "$tnfs" --cd "$orig" >"$work/log" 2>&1 || fail "Test drive: $(cat "$work/log")"
grep -q "^track piece: loop is track [0-9]" "$work/log" || fail "Test drive does not print the game's line on the piece: $(cat "$work/log")"
grep -q "The game took loop as track" "$work/log" || fail "Test drive does not say the game took the piece: $(cat "$work/log")"
[ -d "$driver/mods" ] && fail "Test drive installed into the player's folder"
[ -f "$driver/logs/spirited-drive.log" ] && fail "Test drive's game wrote its log in the player's folder"
fi

[ "$failures" -eq 0 ] && echo "editor_e2e_track ($part): ok"
exit "$failures"
