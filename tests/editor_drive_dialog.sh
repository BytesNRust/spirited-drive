#!/bin/sh
# Studio M3 PR5: the Drive dialog's choice. A track of the workspace is built, the dialog picks it with the game's car 0 and Test drive starts; the game's command line takes the
# piece through the edition (--drive <id>, no --mods), the choice is kept in <project>/studio/drive.ini and comes back when the dialog is opened again, and the build is Tested once a drive on it took the piece and ended (its
# studio/state.ini holds the zip's hash), and not before. A pick of two of the game's pieces is refused (the old Test race is for that).
# usage: editor_drive_dialog.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/WAGON.CFM" ] && [ -d "$data/car_masks/Wagon" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
mkdir -p "$work/ws/tracks" || exit 1
# each run named with its time first, and stopped on its own well before ctest's limit: a hung run then fails with its log (ctest's stop loses it)
limit=${DRIVE_DIALOG_RUN_LIMIT:-150}
run() {   # every Studio run of the test goes through it
    runs=$((runs + 1)); echo "run $runs $(date +%T): $*"
    rm -f "$work/late"; : >"$work/log"
    "$editor" "$@" >>"$work/log" 2>&1 &
    run_pid=$!
    ( sleep "$limit"; : >"$work/late"; echo "run $runs: stopped, not ended after $limit s" >>"$work/log"; kill "$run_pid"; sleep 10; kill -9 "$run_pid" ) >/dev/null 2>&1 &
    watch_pid=$!
    wait "$run_pid"; rc=$?
    kill "$watch_pid" 2>/dev/null; wait "$watch_pid" 2>/dev/null
    [ ! -e "$work/late" ] || { cat "$work/log" >&2; rc=1; }
    return "$rc"
}
studio() { run "$@" --user "$work/player$((runs + 1))" --workspace "$work/ws"; }
track="$work/ws/tracks/loop"

studio "$track" --frames 2 --save || fail "New track: $(cat "$work/log")"
studio "$track" --frames 2 --build || fail "Build: $(cat "$work/log")"
[ -f "$track/build/loop.zip" ] || { fail "Build made no zip: $(cat "$work/log")"; exit "$failures"; }

studio "$track" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-pick:1,0,0,0,drive-night:1,drive-start,drive-print,race-log,race-stop || fail "Drive: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--drive loop" || fail "the command line takes the own track: $(grep '^drive' "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--type 0" || fail "a drive with no race picked is not a time trial: $(grep '^drive' "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--mods" && fail "the piece is not given by --mods: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 night=1 tested=0' "$work/log" || fail "the choice after the start (not Tested yet): $(grep '^drive choice' "$work/log")"
grep -q "^drive note: Drive, night" "$work/log" || fail "the drive is not at night: $(grep '^drive' "$work/log")"
grep -q '^race end: Stopped.' "$work/log" || fail "Stop did not end the game: $(grep '^race' "$work/log")"
[ -f "$track/studio/drive.ini" ] || fail "the choice was not kept in studio/drive.ini"

# Studio keeps the game's settings in a folder of its own: what the game saved in a drive (here, on its window closing: Stop) is there for the next one
mkdir -p "$work/prefs" || exit 1
drive() { TNFS_STUDIO_PREFS="$work/prefs" studio "$track" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-start,poll-wait:30,race-stop,drive-wait:6000; }
drive || fail "Drive, keeping settings: $(cat "$work/log")"
# nothing changed in that drive: Studio gets no settings of its own (the game's own rewrites are no change)
[ ! -e "$work/prefs/game-settings/config.dat" ] && [ ! -e "$work/prefs/game-settings/restomod.cfg" ] || fail "an unchanged drive left Studio with settings of its own: $(ls -R "$work/prefs"; cat "$work/prefs/game-settings/restomod.cfg")"

studio "$track" --frames 2 --steps drive-open,drive-print || fail "Drive again: $(cat "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 night=1 tested=1' "$work/log" || fail "the kept choice (and the Tested build) did not come back: $(grep '^drive' "$work/log")"

# the open track is the one driven: picking another track changes nothing, and its build stays Tested
studio "$track" --frames 2 --steps drive-open,drive-pick:0,0,0,0,drive-print || fail "Drive, another track: $(cat "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 .*tested=1' "$work/log" || fail "the open track was swapped for another: $(grep '^drive choice' "$work/log")"

# a track opened from outside the workspace is driven too, not asked to be picked
mkdir -p "$work/elsewhere" && cp -R "$track" "$work/elsewhere/away" && rm -rf "${work:?}/elsewhere/away/studio/drive.ini" || exit 1
studio "$work/elsewhere/away" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-start,drive-print,race-stop || fail "Drive of a track outside the workspace: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--drive loop" || fail "the outside track is not the one driven: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=away own=1 ' "$work/log" || fail "the outside track is not the choice: $(grep '^drive choice' "$work/log")"

# the kind of race: a time trial until another is clicked, then kept with the choice and given to the game
studio "$track" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-pick:1,0,0,0,ui-click:drive_race_1,drive-start,drive-print,race-stop || fail "Drive, head to head: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--type 1" || fail "the game is not given the race: $(grep '^drive' "$work/log")"
grep -q '^drive choice: .*race=1' "$work/log" || fail "the race is not in the choice: $(grep '^drive choice' "$work/log")"
studio "$track" --frames 2 --steps drive-open,drive-print || fail "Drive, the race again: $(cat "$work/log")"
grep -q '^drive choice: .*race=1' "$work/log" || fail "the kept race did not come back: $(grep '^drive choice' "$work/log")"

studio "$track" --game "$work/gone" --cd "$orig" --frames 2 --steps drive-open,drive-pick:1,0,0,0,drive-start || true
grep -q '^drive: Settings opened' "$work/log" || fail "a Drive with no game did not ask where it is: $(grep '^drive' "$work/log")"

# an installed car of the player's folder: listed, given to the game by its id, the player's folder left as it was
inst="$work/installed"
mkdir -p "$inst/mods/spare" || exit 1
printf 'id=spare\nname=Spare car\nversion=1\ntype=car\nstem=SPARE\n' >"$inst/mods/spare/mod.ini"
cp -R "$inst/mods" "$work/installed.before"
run "$track" --workspace "$work/ws" --user "$inst" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-pick:1,0,2,0,drive-start,drive-print,race-stop || fail "Drive with an installed car: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--car spare" || fail "the game is not given the installed car: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=loop own=1 car=spare own=2 ' "$work/log" || fail "the installed car is not the choice: $(grep '^drive choice' "$work/log")"
diff -r "$work/installed.before" "$inst/mods" >/dev/null || fail "the player's mods folder was written"
# the kept choice names it: once uninstalled, Drive says so instead of starting
rm -rf "${inst:?}/mods/spare"
run "$track" --workspace "$work/ws" --user "$inst" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-start
grep -q '^drive: drive: spare is not installed any more' "$work/log" || fail "an uninstalled car is not said: $(grep '^drive' "$work/log")"

# a whole track (a kit): the wizard makes it, and Test drive builds it and gives the game the piece
mkdir -p "$work/ws2" || exit 1
run --workspace "$work/ws2" --user "$work/player$((runs + 1))" --cd "$orig" --port-data "$data" --game "$tnfs" --frames 6 \
    --steps "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,ui-click:wizard_name,patience:5,ui-text:Alps,patience:5,ui-click:wizard_create,patience:30,drive-open,drive-pick:1,0,0,0,drive-start,drive-print,race-log,race-stop" || fail "Drive of a whole track: $(tail -8 "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--drive alps" || fail "the command line takes the whole track: $(grep '^drive' "$work/log")"
grep -q '^race end: .*The game took alps as track' "$work/log" || fail "the game did not take the whole track: $(grep '^race' "$work/log")"
[ -f "$work/ws2/tracks/alps/build/alps.zip" ] || fail "Drive did not build the kit"
# opened again from its folder, Deliver builds it and installs it for testing
studio "$work/ws2/tracks/alps" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 6 \
    --steps ui-click:deliver,patience:5,ui-click:track_build,patience:60,ui-click:zip_write,patience:60,ui-click:deliver,patience:5,ui-click:track_install,poll-wait:30,status || fail "Install of a whole track: $(tail -8 "$work/log")"
grep -q 'installed into ' "$work/log" || fail "the whole track was not installed: $(tail -3 "$work/log")"
grep -q 'installed into .*edition.*Restomod' "$work/log" || fail "Install does not say what turns the track on: $(tail -3 "$work/log")"
exit "$failures"
