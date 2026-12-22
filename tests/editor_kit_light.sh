#!/bin/sh
# The Light step of a whole track, with no CD (tests/track_kit_fixture.sh): the Track light panel on the kit's own light files, one for each stage.
# The kit has a light.txt for stage 1 only.
# usage: editor_kit_light.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$1" >"$work/log" 2>&1; }
open="ui-click:step_Light,patience:10"

run "$open,light-print" || fail "the Light step: $(tail -5 "$work/log")"
grep -q '^light: MYROAD1 nodes [1-9][0-9]* .* tunnels 1 ' "$work/log" || fail "stage 1's file is not the one shown: $(grep '^light' "$work/log")"

run "$open,sun:120,30,70,save,light-print" || fail "edit and Save: $(tail -5 "$work/log")"
grep -q '^ *sun 120 30 70' "$kit/stage1/light.txt" || fail "Save did not write stage1/light.txt: $(cat "$kit/stage1/light.txt")"
grep -q '^tunnel 2 3$' "$kit/stage1/light.txt" || fail "Save lost the tunnel: $(cat "$kit/stage1/light.txt")"
[ ! -d "$kit/light" ] || fail "an own track's light folder appeared in the kit"

run "$open,sun:100,20,50,ui-click:kit_light_stage_2,patience:10,light-print" || fail "stage switch with an unsaved edit: $(tail -5 "$work/log")"
grep -q '^light: MYROAD1 .*(unsaved)' "$work/log" || fail "an unsaved edit must keep its stage: $(grep '^light' "$work/log")"

run "$open,ui-click:kit_light_stage_2,patience:10,light-print,sun:90,45,60,save" || fail "stage 2: $(tail -5 "$work/log")"
grep -q '^light: MYROAD2 ' "$work/log" || fail "stage 2 is not shown: $(grep '^light' "$work/log")"
grep -qx '# tunnel looks: percent of the open road (light_tunnel_scale.py)' "$kit/stage2/light.txt" || fail "a new light file has no scale mark: $(cat "$kit/stage2/light.txt")"
grep -q '^ *sun 90 45 60' "$kit/stage2/light.txt" || fail "stage 2's file was not saved: $(cat "$kit/stage2/light.txt" 2>&1)"
grep -q '^ *sun 120 30 70' "$kit/stage1/light.txt" || fail "stage 1's file changed with stage 2's: $(cat "$kit/stage1/light.txt")"

run "$open,sun:80,25,40,build" || fail "build with an unsaved light edit: $(tail -5 "$work/log")"
grep -q '^ *sun 80 25 40' "$kit/build/piece/track_light/MYROAD1.txt" || fail "the built piece does not hold the light as the panel shows it: $(cat "$kit/build/piece/track_light/MYROAD1.txt" 2>&1)"

# Undo and Redo on the Light step take back the light, not the road
run "$open,sun:120,30,70,save,sun:100,20,50,undo,save" || fail "undo of a light edit: $(tail -5 "$work/log")"
grep -q '^ *sun 120 30 70' "$kit/stage1/light.txt" || fail "Undo did not take back the light edit: $(cat "$kit/stage1/light.txt")"
run "$open,sun:100,20,50,undo,redo,save" || fail "redo of a light edit: $(tail -5 "$work/log")"
grep -q '^ *sun 100 20 50' "$kit/stage1/light.txt" || fail "Redo did not bring the light edit back: $(cat "$kit/stage1/light.txt")"

# a stage that does not open (its light file is not one): the stage switch stays, so the other stage can be chosen again
printf 'not a light file\n' > "$kit/stage2/light.txt"
perl -e 'alarm 120; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$open,ui-click:kit_light_stage_2,patience:10,ui-click:kit_light_stage_1,patience:10,light-print" >"$work/log" 2>&1 || fail "back from a stage that does not open: $(tail -5 "$work/log")"
grep -q '^light: MYROAD1 ' "$work/log" || fail "stage 1 was not opened again: $(grep '^light' "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
