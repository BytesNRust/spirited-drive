#!/bin/sh
# Clone > Track > Whole track of one of the game's circuits (M9 PR6): the window offers it after the three open roads, the kit opened is a circuit with
# the circuit's lap set, and its Zip to share carries none of the CD's files. Needs the player's game files (original/): skipped without them.
# usage: editor_clone_circuit.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/MISC/TR2.TRI" ] || { echo "skip: no game files in $repo/original"; exit 77; }
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/u"
typed() { echo "ui-click:wizard_name,patience:5,ui-text:$1,patience:5,ui-click:wizard_create,patience:30,title"; }
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --game no-game --frames 6 --steps "$1" >"$work/log" 2>&1; }

# the fifth of the list: TR2 (Alpine, City, Coastal, TR1, TR2), a short circuit
zipping="ui-click:deliver,patience:5,ui-click:track_build,patience:60,ui-click:zip_write,patience:60"
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,ui-click:wizard_base,patience:5,ui-click:wizard_base_4,patience:5,$(typed 'My loop')" ||
    fail "Clone of a circuit: $(tail -3 "$work/log")"
for line in id=my-loop kind=circuit segments=1 laps=short; do
    grep -qx "$line" "$ws/tracks/my-loop/mod.ini" 2>/dev/null || fail "the kit's mod.ini lacks $line: $(cat "$ws/tracks/my-loop/mod.ini" 2>&1)"
done
grep -qx 'base=TR2' "$ws/tracks/my-loop/studio/origin.ini" 2>/dev/null || fail "the kit does not say what it was made from"
run "open-ws:1,0,patience:30,ui-click:deliver,patience:5,ui-click:track_build,patience:60,print-zip,ui-click:zip_write,patience:60" || fail "Zip of a circuit kit: $(tail -5 "$work/log")"
shared="$ws/tracks/my-loop/build/my-loop-0.1.zip"
[ -f "$shared" ] || fail "no my-loop-0.1.zip to share: $(tail -5 "$work/log")"
other=$(unzip -Z1 "$shared" 2>/dev/null | grep -vE '^(mod\.ini|files\.ini)$|^(patches|track_light|track_masks)/')
[ -z "$other" ] || fail "the zip to share holds files of the CD: $(echo "$other" | head -3)"

# a circuit's road cannot be cut or lengthened: Repeat and Cut are off, not an error after the press
for button in kit_road_repeat kit_road_cut; do
    run "open-ws:1,0,patience:30,ui-click:step_Layout,patience:10,ui-at:kit_road_from,0.2,ui-text:40,key:Return,patience:5,ui-click:$button,patience:5,status" || fail "$button on a circuit: $(tail -5 "$work/log")"
    grep -q '^status.*reshape' "$work/log" && fail "$button on a circuit was on: $(grep '^status' "$work/log")"
done

exit $failures
