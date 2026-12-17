#!/bin/sh
# "A/B with the original" of a whole track (the game's files needed): the Card step's button photographs the kit and the CD's stage at the picked node, the window flips between them.
# usage: editor_track_ab.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA STUDIO
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
studio_cli=$5
[ -r "$orig/SIMDATA/CARFAMS/P911.CFM" ] && [ -r "$orig/SIMDATA/MISC/CL2.TRI" ] || { echo "skip: no game files in $orig"; exit 77; }

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio_cli" track kit --data "$orig" --port-data "$data" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit "$failures"; }

"$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$orig" --port-data "$data" --game "$tnfs" --frames 6 \
    --steps "ui-click:step_Card,patience:10,ui-click:kit_plan_stage2,patience:10,ui-at:kit_road_from,0.2,ui-text:400,key:Return,patience:5,ui-click:kit_road_ab,ab,print-ab,print-ab-diff,ui-click:ab_flip,patience:3,print-ab" >"$work/log" 2>&1 \
    || fail "A/B of the track: $(tail -15 "$work/log")"
[ "$(grep '^ab: ' "$work/log" | tr '\n' ' ')" = "ab: project ab: original " ] || fail "the window does not show the project and flip to the original: $(grep '^ab' "$work/log")"
# an untouched clone at the same node looks as the original does
awk '/^ab diff: / { ok = ($3 * 100 < $5) } END { exit !ok }' "$work/log" || fail "the two photos are not of the same place: $(grep '^ab diff' "$work/log")"
[ "$failures" = 0 ] && echo ok
exit "$failures"
