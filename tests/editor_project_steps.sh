#!/bin/sh
# The step navigator in the bar under the menu, headless: an own track has the steps Card, Layout, Edges and scenery, Look, Light and Gameplay; none is active until one is clicked; a click shows that
# step's panels and the bottom row (Problems, Log, Changes) and closes the mode's other panels; the active step is kept in the ini and read back.
# usage: editor_project_steps.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
for s in Card Layout "Edges and scenery" Look Light Gameplay; do echo "$out" | grep -q "^step [0-9]: $s\$" || fail "the track has no step $s: $out"; done
echo "$out" | grep -q ' \*$' && fail "a step is active before any click: $out"

# a step shows its panels and the bottom row, and the active step moves to it
out=$("$editor" "$work/p" --user "$work/u1" --window 1440x900 --frames 4 --steps ui-click:step_Light,print-step,print-panels 2>&1)
echo "$out" | grep -q '^step [0-9]: Light \*$' || fail "the step Light cannot be chosen: $out"
echo "$out" | grep -q "^panel [0-9]*: Points: closed" || fail "step Light: Points is not closed: $out"
echo "$out" | grep -q "^panel [0-9]*: Problems: open" || fail "step Light: Problems is not open: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Card,print-step,print-panels 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "Card is not the active step after its click: $out"
for p in Project Track Viewport Problems Log Changes; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Card: $p is not open: $out"; done
for p in Points Point; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Card: $p is not closed: $out"; done
grep -q '^Step=track:Card$' "$work/u/track-editor.ini" || fail "the active step is not kept in the ini: $(cat "$work/u/track-editor.ini" 2>/dev/null)"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "the active step was not read back from the ini: $out"

# Edges and scenery is where the road profile is set: its tab is in front of the bottom row's, not behind Problems; the Viewport stays in front too
out=$("$editor" "$work/p" --user "$work/u-edges" --window 1440x900 --frames 4 --steps "ui-click:step_Edges and scenery,layout-settled:30,print-panels" 2>&1)
echo "$out" | grep -q '^front:.*\[Road profile\]' || fail "step Edges and scenery: Road profile is not the tab in front: $out"
echo "$out" | grep -q '^front:.*\[Viewport\]' || fail "step Edges and scenery: the Viewport is not in front: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Layout,print-panels 2>&1)
for p in Points Point Viewport; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Layout: $p is not open: $out"; done
for p in Project Track; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Layout: $p is not closed: $out"; done

# each step has a dock of its own: a click on a step rebuilds the dock for that step's panels (the panels of the step side by side, the others closed), so Card and
# Layout dock differently; Window > Reset layout (--reset-layout) gives the active step's dock back (and keeps the step), not the first run's; an ini from an
# earlier layout version (no LayoutVersion line) is discarded: its closed panels are open again
cat > "$work/docks.py" <<'PY'
import re, sys
out, window = [], None
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    m = re.match(r"\[Window\]\[(.*)\]$", line)
    if m:
        window = m.group(1)
        continue
    if line.startswith("["):
        window = None
    if window in sys.argv[2:] and re.match(r"DockId=", line):
        out.append(window + " " + re.sub(r",\d+$", "", line))
    if line.strip().startswith(("DockSpace", "DockNode")):
        out.append(re.sub(r" (Pos|Size|Selected)=\S+", "", line.strip()))
print("\n".join(sorted(out)))
PY
for s in Card Layout; do
    "$editor" "$work/p" --user "$work/ud-$s" --window 1440x900 --frames 12 --steps ui-click:step_$s >"$work/log" 2>&1 || fail "step $s: $(cat "$work/log")"
    python3 "$work/docks.py" "$work/ud-$s/track-editor.ini" Viewport Project Track Points Node >"$work/dock-$s"
done
cmp -s "$work/dock-Card" "$work/dock-Layout" && fail "Card and Layout have the same dock"
grep -q '^LayoutVersion=' "$work/ud-Layout/track-editor.ini" || fail "the layout file has no LayoutVersion line"
# the step's dock is the same one every time, and Reset layout gives it back after a messing: Layout's after its panels were moved
mkdir -p "$work/ud-reset"
cp "$work/ud-Layout/track-editor.ini" "$work/ud-reset/track-editor.ini"
sed -i.bak 's/^DockId=.*$/DockId=0x00000001,0/' "$work/ud-reset/track-editor.ini"
"$editor" "$work/p" --user "$work/ud-reset" --window 1440x900 --reset-layout --frames 14 --steps print-step,layout-settled:30,print-panels >"$work/log" 2>&1 || fail "Reset layout with a step: $(cat "$work/log")"
python3 "$work/docks.py" "$work/ud-reset/track-editor.ini" Viewport Project Track Points Node >"$work/dock-reset"
cmp -s "$work/dock-Layout" "$work/dock-reset" || fail "Reset layout did not give step Layout's dock back: $(diff "$work/dock-Layout" "$work/dock-reset")"
grep -q '^Step=track:Layout$' "$work/ud-reset/track-editor.ini" || fail "Reset layout dropped the active step"
grep -q "^panel [0-9]*: Project: closed" "$work/log" || fail "after Reset layout the step's other panels are open: $(cat "$work/log")"
mkdir -p "$work/ud-old"
printf '[StudioSettings][Editor]\nClosed=Points\nStep=track:Card\n\n' > "$work/ud-old/track-editor.ini"
out=$("$editor" "$work/p" --user "$work/ud-old" --window 1440x900 --frames 4 --steps print-step,print-panels 2>&1)
echo "$out" | grep -q "^panel [0-9]*: Points: open" || fail "an ini of an earlier layout version was kept: $out"
echo "$out" | grep -q ' \*$' && fail "an ini of an earlier layout version kept its step: $out"

# each step remembers its own arrangement: the Track panel closed on Card (the Window menu) stays closed on Card after Layout and back, and after a restart; Layout
# keeps its own. Window > Reset layout gives the step its default again
step() { "$editor" "$work/p" --user "$work/um" --window 1440x900 --frames 6 --steps "$1" 2>&1; }
out=$(step "ui-click:step_Card,layout-settled:30,panel:1,poll-wait:0.5,print-panels,ui-click:step_Layout,print-panels,ui-click:step_Card,print-panels")
[ "$(echo "$out" | grep '^panel [0-9]*: Track:' | awk '{print $4}' | tr -d '\n')" = "closed,closed,closed," ] || fail "Card did not keep its closed panel over Layout: $(echo "$out" | grep ': Track:')"
out=$(step "ui-click:step_Layout,print-panels,ui-click:step_Card,print-panels")
[ "$(echo "$out" | grep '^panel [0-9]*: Track:' | awk '{print $4}' | tr -d '\n')" = "closed,closed," ] || fail "Card did not keep its closed panel over a restart: $(echo "$out" | grep ': Track:')"
out=$("$editor" "$work/p" --user "$work/um" --window 1440x900 --reset-layout --frames 14 --steps layout-settled:30,print-panels 2>&1)
echo "$out" | grep -q '^panel [0-9]*: Track: open, drawn, docked' || fail "Reset layout did not give Card its default: $out"

# going back and forth between steps leaves each one's sizes as they were
round="ui-click:step_Layout,ui-click:step_Card"
once=$(step "$round,layout-settled:30,print-panels")
more=$(step "$round,$round,$round,$round,layout-settled:30,print-panels")
[ "$(echo "$once" | grep '^size: ')" = "$(echo "$more" | grep '^size: ')" ] || fail "the sizes drift between steps: $(echo "$once" | grep '^size: ') then $(echo "$more" | grep '^size: ')"

# a view brought back keeps the Viewport as the part that grows with the window, not a side or bottom panel
step "ui-click:step_Layout,ui-click:step_Card" >/dev/null || fail "choosing the steps"
small=$(step "ui-click:step_Layout,ui-click:step_Card,layout-settled:30,print-panels")
big=$("$editor" "$work/p" --user "$work/um" --window 2000x1200 --frames 14 --steps layout-settled:30,print-panels 2>&1)
width() { echo "$1" | sed -n "s/^size: $2: \([0-9]*\) x .*/\1/p" | tail -1; }
[ $(($(width "$big" Viewport) - $(width "$small" Viewport))) -ge 400 ] 2>/dev/null || fail "the Viewport did not grow with the window: $(width "$small" Viewport) to $(width "$big" Viewport), Track $(width "$small" Track) to $(width "$big" Track)"

# opening a project applies a step, so the lit button and the screen agree: with nothing remembered it is Card, not every panel at once
out=$("$editor" "$work/p" --user "$work/um2" --window 1440x900 --frames 14 --steps layout-settled:30,print-panels 2>&1)
echo "$out" | grep -q '^panel [0-9]*: Track: open, drawn, docked' || fail "an opened project does not show the Card step: $out"
echo "$out" | grep -q '^panel [0-9]*: Points: closed' || fail "an opened project shows a panel of another step: $(echo "$out" | grep Points)"

# a step's line emptied or cut short in the ini (a disk that filled up) splits nothing: the reader stops at the end of the line
grep -q '^View=track-[0-9A-F]*:Card=' "$work/um2/track-editor.ini" || fail "no View line for Card: $(cat "$work/um2/track-editor.ini")"
sed -i.bak 's/^\(View=track-[0-9A-F]*:Card\)=.*/\1=/' "$work/um2/track-editor.ini"
"$editor" "$work/p" --user "$work/um2" --window 1440x900 --frames 14 >"$work/log" 2>&1 || fail "an emptied View line: $(cat "$work/log")"
grep '^DockSpace' "$work/um2/track-editor.ini" | grep -q 'Split=' && fail "an emptied View line split the dock: $(grep -A4 '^DockSpace' "$work/um2/track-editor.ini")"

# a layout saved before a panel came into its step gets that panel once, docked; closed after that, it stays closed
old() { "$editor" "$work/p" --user "$work/um3" --window 1440x900 --frames 8 --steps "$1" 2>&1; }
old "ui-click:step_Layout,layout-settled:30" >/dev/null || fail "old layout: the first run"
line=$(grep '^View=track-[0-9A-F]*:Layout=' "$work/um3/track-editor.ini") || fail "old layout: no View line for Layout"
sed -i.bak "s/^\(View=track-[0-9A-F]*:Layout\)=.*/\1=[*Viewport]/" "$work/um3/track-editor.ini"   # as an older Studio wrote it: no list of the step's panels
out=$(old "layout-settled:30,print-panels")
echo "$out" | grep -q '^panel [0-9]*: Live view: open, .*docked' || fail "an older layout did not get the step's Live view: $(echo "$out" | grep ': Live view:')"
live=$(echo "$out" | sed -n 's/^panel \([0-9]*\): Live view: .*/\1/p' | head -1)
old "layout-settled:30,panel:$live,poll-wait:0.5" >/dev/null || fail "old layout: closing Live view"
out=$(old "layout-settled:30,print-panels")
echo "$out" | grep -q '^panel [0-9]*: Live view: closed' || fail "a Live view closed by hand came back: $(echo "$out" | grep ': Live view:')"

# a panel of another step opened from the Window menu comes docked, as a tab, never floating, and the step keeps it
idx=$(step "ui-click:step_Card,print-panels" | sed -n 's/^panel \([0-9]*\): Points: .*/\1/p' | head -1)
[ -n "$idx" ] || fail "no Points panel listed"
out=$(step "ui-click:step_Card,layout-settled:30,panel:$idx,layout-settled:30,print-panels,ui-click:step_Layout,ui-click:step_Card,layout-settled:30,print-panels")
[ "$(echo "$out" | grep -c '^panel [0-9]*: Points: open, .*docked')" = 2 ] || fail "Points opened on Card from the Window menu is not docked and kept: $(echo "$out" | grep ': Points:')"

# Window > Reset this view gives the step in sight its default and leaves the others; Reset all views gives every step its default
pidx() { step "print-panels" | sed -n "s/^panel \([0-9]*\): $1: .*/\1/p" | head -1; }
track=$(pidx Track); points=$(pidx Points)
state() { echo "$out" | grep "^panel [0-9]*: $1:" | awk -v f="$2" '{ sub(/.*: /, ""); }; NR == f { sub(/,.*/, ""); print }'; }
mess="ui-click:step_Card,layout-settled:30,panel:$track,poll-wait:0.5,ui-click:step_Layout,layout-settled:30,panel:$points,poll-wait:0.5"
out=$(step "$mess,reset-layout,layout-settled:30,print-panels,ui-click:step_Card,layout-settled:30,print-panels")
[ "$(state Points 1) $(state Track 2)" = "open closed" ] || fail "Reset this view did not reset Layout alone: $(echo "$out" | grep -E ': (Track|Points):')"
out=$(step "$mess,reset-views,layout-settled:30,print-panels,ui-click:step_Card,layout-settled:30,print-panels")
[ "$(state Points 1) $(state Track 2)" = "open open" ] || fail "Reset all views did not reset every step: $(echo "$out" | grep -E ': (Track|Points):')"

# an own car: Card, Model, Look, Handling and Sound; with the player's game files only
repo=${2:-}
if [ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ]; then
    mkdir -p "$work/ws"
    car() { "$editor" --workspace "$work/ws" --user "$work/uc" --cd "$repo/original" --port-data "$repo/data" "$@" 2>&1; }
    out=$(car --frames 10 --steps new-car:0,print-step) || fail "New car: $out"
    for s in Card Model Look Handling Sound; do echo "$out" | grep -q "^step [0-9]: $s\$" || fail "the car has no step $s: $out"; done
    # the Window menu shades what this kind of project has not got, never hides it: the Tweak panel is a retouch's
    mkdir -p "$work/ws2"
    out=$("$editor" --workspace "$work/ws2" --user "$work/uc2" --cd "$repo/original" --port-data "$repo/data" --frames 10 --steps new-car:0,print-panels 2>&1) || fail "New car: $out"
    echo "$out" | grep -q '^shaded: Tweak (' || fail "an own car's Window menu does not shade Tweak: $out"
fi

# a traffic car (masks only): the one step Look
if [ -f "$repo/original/SIMDATA/CARFAMS/AXXESS.CFM" ] && [ -d "$repo/data/car_masks/axxess" ]; then
    "$editor" --export-car AXXESS --into "$work/tcars" --cd "$repo/original" --port-data "$repo/data" --frames 1 --user "$work/ut" >"$work/log" 2>&1 || fail "export AXXESS: $(cat "$work/log")"
    out=$("$editor" "$work/tcars/axxess" --port-data "$repo/data" --user "$work/ut2" --frames 6 --steps print-step 2>&1)
    echo "$out" | grep -q '^step [0-9]: Look$' || fail "a traffic car has no step Look: $out"
    for s in Card Model Handling Sound; do echo "$out" | grep -q "^step [0-9]: $s" && fail "a traffic car has the step $s: $out"; done
fi

[ "$failures" -eq 0 ] && echo "editor_project_steps: ok"
exit "$failures"
