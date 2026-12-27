#!/bin/sh
# The sky of a whole track in the window, with no CD (tests/track_kit_fixture.sh), headless: the Look step's Sky panel changes one value
# of the stage picked, the built track has it, and the panel puts the file back as it was opened.
# usage: editor_kit_sky.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
# a failure also says which check it was and how the last run went, in GATE-LOG lines (tests/gate_note.sh)
. "$(dirname "$0")/gate_note.sh"
rc=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); gate_note editor_kit_sky_panel "$*" "$rc" "$work/log"; }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }
cp "$kit/stage1/info.txt" "$work/info1.txt"
cp "$kit/stage2/info.txt" "$work/info2.txt"

run() { gate_start; "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$1" >"$work/log" 2>&1; rc=$?; return "$rc"; }
# value FILE N: the value of the Nth data line, from 0 (comments and empty lines are not counted, as the game reads it)
value() { awk -v want="$2" '{ sub(/\r$/, "") } !/^#/ && NF { if (n++ == want) { print $1; exit } }' "$1"; }
open="ui-click:step_Look,patience:10,ui-focus:Sky,patience:10"

run "$open,ui-click:kit_sky_horizon,key:Cmd+A,ui-text:42,key:Tab,patience:5" || fail "the Sky panel: $(tail -5 "$work/log")"
[ "$(value "$kit/stage1/info.txt" 11)" = 42 ] || fail "the horizon offset is $(value "$kit/stage1/info.txt" 11), not 42"
cmp -s "$kit/stage2/info.txt" "$work/info2.txt" || fail "stage 2 changed with stage 1"
rm -rf "$kit/build"
gate_start; "$studio" track build "$kit" >"$work/log" 2>&1; rc=$?; [ "$rc" -eq 0 ] || fail "build: $(cat "$work/log")"
[ "$(value "$kit/build/piece/SIMDATA/MISC/MYROAD1INFO" 11)" = 42 ] || fail "the built track's horizon offset is not 42"

run "$open,ui-click:kit_sky_stage,patience:5,ui-click:kit_sky_stage_2,patience:5,ui-click:kit_sky_red,key:Cmd+A,ui-text:64,key:Tab,patience:5" || fail "stage 2: $(tail -5 "$work/log")"
[ "$(value "$kit/stage2/info.txt" 18)" = 64 ] || fail "stage 2's red is $(value "$kit/stage2/info.txt" 18), not 64"
[ "$(value "$kit/stage1/info.txt" 11)" = 42 ] || fail "stage 1 lost its value"

# the ring off, then everything back as the panel first read it in this run
ring=$(value "$kit/stage1/info.txt" 10)
run "$open,ui-click:kit_sky_ring,patience:5" || fail "the ring: $(tail -5 "$work/log")"
[ "$(value "$kit/stage1/info.txt" 10)" != "$ring" ] || fail "the ring did not change from $ring"
cp "$kit/stage1/info.txt" "$work/before.txt"
run "$open,ui-click:kit_sky_horizon,key:Cmd+A,ui-text:7,key:Tab,patience:5,ui-click:kit_sky_back,patience:5" || fail "Put it back: $(tail -5 "$work/log")"
cmp -s "$kit/stage1/info.txt" "$work/before.txt" || fail "Put it back did not restore the file"

# the project bar's state follows what the panel writes, not only Save: a file newer than the last zip is a Draft again
run "zip-ask,zip-wait,zip-write,patience:10,$open,print-label,stall:1100,ui-click:kit_sky_horizon,key:Cmd+A,ui-text:9,key:Tab,patience:5,print-label" || fail "the label over a sky change: $(tail -5 "$work/log")"
[ "$(sed -n 's/^label: //p' "$work/log" | tr '\n' '/')" = "My Road · Clone · Delivered/My Road · Clone · Draft/" ] || fail "the label over a sky change: $(grep '^label' "$work/log")"

# every panel of a whole track is in the Window menu, the last one too
run print-panels || fail "the panels: $(tail -5 "$work/log")"
grep -q "^panel [0-9]*: Log:" "$work/log" || fail "the Log panel is not listed: $(grep '^panel\|^unlisted' "$work/log")"
grep -q "^unlisted:$" "$work/log" || fail "a panel is drawn but not listed: $(grep '^unlisted' "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
