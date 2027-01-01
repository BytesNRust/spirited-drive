#!/bin/sh
# A circuit from the Studio to the finish (M9 PR5): the new circuit's Drive is a race of two laps, and the built piece is raced by the autopilot to the
# end of them and the circuit's results screen. Needs the game's files (original/).
# usage: editor_circuit_drive.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no game files in $orig"; exit 77; }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ASAN_OPTIONS=detect_leaks=0
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/u" "$work/driver" "$work/race" "$work/piece"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/race"

"$editor" --workspace "$ws" --user "$work/u" --cd "$orig" --port-data "$data" --game "$tnfs" --frames 6 \
    --steps ui-click:origin_new,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_circuit,patience:5,ui-click:wizard_name,patience:5,ui-text:Ring,patience:5,ui-click:wizard_create,patience:30,title >"$work/log" 2>&1 ||
    { echo "FAIL: New circuit: $(tail -3 "$work/log")" >&2; exit 1; }

# 1. Test drive: the game takes the piece and races two laps of it (the editor's output stops at the piece's line, so a stand-in notes what it was given)
game="$work/game.sh"
printf '#!/bin/sh\necho "TNFS_LAPS=${TNFS_LAPS:-none}" >>"%s"\nexec "%s" "$@"\n' "$work/env" "$tnfs" >"$game"
chmod +x "$game"
"$editor" "$ws/tracks/ring" --user "$work/driver" --cd "$orig" --port-data "$data" --game "$game" --frames 2 --test-drive >"$work/log" 2>&1 || fail "Test drive: $(tail -5 "$work/log")"
grep -q "^track piece: ring is track [0-9]" "$work/log" || fail "Test drive does not print the game's line on the piece: $(tail -5 "$work/log")"
grep -qx "TNFS_LAPS=2" "$work/env" 2>/dev/null || fail "the circuit's Drive is not two laps: $(cat "$work/env" 2>&1)"

# 2. The piece the Studio built, raced to the end of its two laps
unzip -q "$ws/tracks/ring/build/ring.zip" -d "$work/piece" || { echo "FAIL: no zip from Drive" >&2; exit 1; }
script="0:WAIT:mark:results=circuit:120,300:ENTER,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:music close:60"
TNFS_CLOCK_RATE=8 TNFS_AUTOPILOT=1 TNFS_LAPS=2 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT=$script \
    "$tnfs" --data "$orig" --mods "$work/piece" --user "$work/race" --drive ring --car 5 --type 0 >"$work/race.out" 2>"$work/err"
rc=$?
[ "$rc" -eq 0 ] || fail "the race ended with status $rc: $(tail -3 "$work/err")"
log="$work/race/logs/spirited-drive.log"
grep -q "^finish: 0=" "$log" 2>/dev/null || fail "the race did not finish: $(tail -5 "$log" 2>&1)"
grep -q "mark:results=circuit" "$log" 2>/dev/null || fail "no circuit results screen"

# 3. The same piece asking for traffic and police: a head to head in Restomod has the police as patrols round the lap
ini=$(find "$work/piece" -name mod.ini | head -1)
printf 'traffic=yes\npolice=yes\n' >>"$ini"
mkdir -p "$work/chase"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/chase"
TNFS_VERBOSE=1 TNFS_AUTOPILOT=1 TNFS_FRAMES=300 "$tnfs" --data "$orig" --mods "$work/piece" --user "$work/chase" --drive ring --car 5 --type 1 --screenshot "$work/chase.ppm" >"$work/chase.out" 2>"$work/err" ||
    fail "the head to head with police: $(tail -3 "$work/err")"
log="$work/chase/logs/spirited-drive.log"
grep -q "^pursuit: 2 patrols" "$log" 2>/dev/null || fail "no patrols on the circuit: $(grep -i 'piece\|pursuit' "$log" 2>&1 | tail -5)"

exit $failures
