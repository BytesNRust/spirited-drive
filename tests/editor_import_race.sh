#!/bin/sh
# A track imported from Action Ware 6 (M7 PR3), the way a player takes it: Studio's Install builds it and puts it in the player folder, and the game
# races the installed copy (--mods: turning a mod on is the Content screen's). The disc is synthetic (test_editor_aw6_import writes it); the CD is the real one, so it needs the game's files.
# usage: editor_import_race.sh EDITOR TNFS STUDIO TEST_IMPORT ORIGINAL_DIR PORT_DATA
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
studio_cli=$3
import=$4
orig=$5
data=$6
[ -r "$orig/SIMDATA/MISC/AL1.TRI" ] && [ -r "$orig/SIMDATA/MISC/TR3.TRI" ] || { echo "skip: no game files in $orig"; exit 77; }

mkdir "$work/ws"
"$import" --pick "$orig" "$data" "$work/ws" >"$work/dirs" 2>"$work/log" || { echo "FAIL: import: $(cat "$work/log")" >&2; exit 1; }

n=0
for dir in $(cat "$work/dirs"); do
    n=$((n + 1))
    id=$(basename "$dir")
    "$editor" "$dir" --install --game "$tnfs" --frames 2 --user "$work/player" >"$work/log" 2>&1 || fail "Install $id: $(cat "$work/log")"
    grep -q "installed $id" "$work/log" || fail "Install does not say it installed $id: $(cat "$work/log")"
    "$studio_cli" validate "$dir/build/$id.zip" >"$work/log" 2>&1 || fail "validate $id: $(cat "$work/log")"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/player"
    "$tnfs" --data "$orig" --user "$work/player" --mods "$work/player/mods/$id" --drive "$id" --car 5 --racers 1 --node 200 --screenshot "$work/$id.ppm" >"$work/log" 2>&1 || fail "$id did not race: $(tail -5 "$work/log")"
    [ -s "$work/$id.ppm" ] || fail "no frame from $id"
    grep -q "track piece: $id is track" "$work/player/logs/spirited-drive.log" || fail "the game did not take $id as a track piece"
done
[ "$n" -eq 2 ] || fail "a stage and a circuit were wanted: $n projects"

[ "$failures" -eq 0 ] && echo "editor_import_race: ok"
exit "$failures"
