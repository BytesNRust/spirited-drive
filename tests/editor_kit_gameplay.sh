#!/bin/sh
# The Gameplay step of a whole track, with no CD (tests/track_kit_fixture.sh): where the stage starts and finishes and its split points are typed in the window,
# headless, kept in the kit's mod.ini and built into the piece; a value the game refuses is said and not kept.
# usage: editor_kit_gameplay.sh EDITOR STUDIO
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

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --game no-game --cd "$data" --port-data "$port" --window 1280x800 --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "patience:5,ui-click:step_Gameplay,ui-click:kit_gp_start,ui-text:40,key:Return,ui-click:kit_gp_run_off,ui-text:90,key:Return,ui-click:kit_gp_split_1,ui-text:10,ui-click:kit_gp_split_2,ui-text:30,ui-click:kit_gp_split_3,ui-text:50,ui-click:kit_gp_split_4,ui-text:90,key:Return,patience:5,build" ||
    fail "typing the lines: $(tail -8 "$work/log")"
grep -q '^build: built ' "$work/log" || fail "the kit does not build: $(tail -5 "$work/log")"
for l in start=40 run_off=90 splits=10,30,50,90; do
    grep -q "^$l\$" "$kit/mod.ini" || fail "the kit's mod.ini lacks $l: $(cat "$kit/mod.ini")"
    grep -q "^$l\$" "$kit/build/piece/mod.ini" || fail "the piece's mod.ini lacks $l"
done

# Undo takes a box back (Ctrl+Z's command), Redo puts it back
run "patience:5,ui-click:step_Gameplay,ui-click:kit_gp_run_off,key:Backspace,key:Backspace,ui-text:120,key:Return,patience:5,undo,patience:5" || fail "undo of a box: $(tail -8 "$work/log")"
grep -q '^run_off=90$' "$kit/mod.ini" || fail "Undo did not put run_off back: $(cat "$kit/mod.ini")"

# the police cars of a stage: a police=yes car of the workspace ticked is kept in the card and built into the piece
mkdir -p "$work/ws/cars/cop-car"
printf 'id=cop-car\nname=Cop Car\nversion=1\ntype=car\nstem=COPCAR\npolice=yes\n' > "$work/ws/cars/cop-car/mod.ini"
run "patience:5,ui-click:step_Gameplay,ui-click:gp_police_car_0,ui-rect:gp_police_car_0,patience:5,build" || fail "ticking a police car: $(tail -8 "$work/log")"
grep -q '^build: built ' "$work/log" || fail "the kit with a police car does not build: $(tail -5 "$work/log")"
grep -q '^police_car=cop-car$' "$kit/mod.ini" || fail "the kit's mod.ini lacks the police car: $(cat "$kit/mod.ini")"
grep -q '^police_car=cop-car$' "$kit/build/piece/mod.ini" || fail "the piece's mod.ini lacks the police car"

# opened again the boxes show what the card says: emptied, the key leaves the card; a start before the CD's front row is said and not kept
run "patience:5,ui-click:step_Gameplay,ui-click:kit_gp_run_off,key:Backspace,key:Backspace,key:Return,ui-click:kit_gp_start,key:Backspace,key:Backspace,ui-text:10,key:Return,patience:5,ui-rect:kit_gp_refused" ||
    fail "a refused start is not said: $(tail -8 "$work/log")"
grep -q '^run_off=' "$kit/mod.ini" && fail "an emptied run_off stays in the card"
grep -q '^start=40$' "$kit/mod.ini" || fail "a refused start changed the card: $(cat "$kit/mod.ini")"

[ "$failures" -eq 0 ] || exit 1
echo "ok"
