#!/bin/sh
# Circuits in Studio (M9 PR5): New > Track > Circuit makes a closed road that builds into a circuit piece, the Layout step's Circuit box closes and opens a
# track of one's own, and Gameplay picks the card's laps. Headless; no game files are needed.
# usage: editor_circuit.sh EDITOR PORT_DATA
. "$(dirname "$0")/editor_headless_common.sh"
data=$2
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/u" "$work/nocd"

run() { "$editor" "$@" --user "$work/u" --cd "$work/nocd" --port-data "$data" --game no-game --frames 6 >"$work/log" 2>&1; }
card() { unzip -p "$1/build/$(basename "$1").zip" mod.ini 2>/dev/null; }
has() { card "$1" | grep -qx "$2" || fail "$3: the zip's mod.ini lacks $2: $(card "$1" | tr '\n' ' ') $(tail -3 "$work/log")"; }

# 1. New > Track > Circuit: a closed road from the start, a circuit piece with the long set of laps
run --workspace "$ws" --steps ui-click:origin_new,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_circuit,patience:5,ui-click:wizard_name,patience:5,ui-text:Ring,patience:5,ui-click:wizard_create,patience:30,title ||
    fail "New circuit: $(tail -3 "$work/log")"
ring="$ws/tracks/ring"
grep -q '"closed": 1' "$ring/trace.json" 2>/dev/null || fail "the new circuit is not closed: $(cat "$ring/trace.json" 2>&1 | head -5)"
grep -qx "problems=0" "$ring/studio/check.ini" 2>/dev/null || fail "a new circuit has problems: $(cat "$ring/studio/check.ini" 2>&1)"
run "$ring" --build || fail "a new circuit does not build: $(tail -3 "$work/log")"
for line in kind=circuit laps=long segments=1; do has "$ring" "$line" "New circuit"; done

# 2. New > Track is a stage unless Circuit is chosen
run --workspace "$ws" --steps ui-click:origin_new,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_name,patience:5,ui-text:Line,patience:5,ui-click:wizard_create,patience:30,title ||
    fail "New stage: $(tail -3 "$work/log")"
grep -q '"closed"' "$ws/tracks/line/trace.json" && fail "New track made a circuit without being asked"

# 3. Gameplay: the laps of a circuit
run "$ring" --steps ui-click:step_Gameplay,patience:5,ui-click:gp_laps_short,patience:5,save || fail "Gameplay laps: $(tail -3 "$work/log")"
grep -qx "laps=short" "$ring/project.ini" || fail "laps=short is not in project.ini: $(cat "$ring/project.ini")"
run "$ring" --build || fail "build after the laps: $(tail -3 "$work/log")"
has "$ring" laps=short "Gameplay laps"
run "$ws/tracks/line" --steps ui-click:step_Gameplay,patience:5,ui-rect:gp_laps_short && fail "a stage is offered laps"

# 4. The Layout step's Circuit box on a track of one's own: four points closed, built as a circuit; a circuit has no track it races as
square="$ws/tracks/square"
mkdir -p "$square"
printf 'id=square\nname=Square\nauthor=\nstem=SQUARE\nart=\ntraits_from=city\ntraffic=yes\npolice=yes\n' > "$square/project.ini"
printf '{\n  "version": 2,\n  "width": 40.0,\n  "points": [\n    [0, 0],\n    [0, 400],\n    [400, 400],\n    [400, 0]\n  ]\n}\n' > "$square/trace.json"
run "$square" --steps ui-click:step_Layout,patience:5,ui-click:circuit_toggle,patience:5,save || fail "the Circuit box: $(tail -3 "$work/log")"
grep -q '"closed": 1' "$square/trace.json" || fail "the Circuit box did not close the road: $(cat "$square/trace.json")"
run "$square" --build || fail "the closed square does not build: $(tail -3 "$work/log")"
has "$square" kind=circuit "the closed square"
card "$square" | grep -q '^traits_from=' && fail "a circuit's card says traits_from"
for line in traffic=yes police=yes; do
    card "$square" | grep -qx "$line" || fail "a circuit's card lacks $line: $(card "$square")"
done
# the Gameplay step offers them on a circuit
run "$square" --steps ui-click:step_Gameplay,patience:5,ui-click:gp_police,patience:5,ui-click:gp_police_no,patience:5,save || fail "Police on a circuit's Gameplay step: $(tail -3 "$work/log")"
grep -qx police=no "$square/project.ini" || fail "police=no is not in project.ini: $(cat "$square/project.ini")"
run "$square" --steps ui-click:step_Layout,patience:5,ui-click:circuit_toggle,patience:5,save || fail "the Circuit box again: $(tail -3 "$work/log")"
grep -q '"closed"' "$square/trace.json" && fail "the Circuit box did not open the road again"

exit $failures
