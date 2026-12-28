#!/bin/sh
# Open on a Retouch row of My projects opens its tweak, a car's and a track's (every one said the game's files were not found: the row's id was turned into a tweak id twice).
# Needs the player's game files (original/): skipped without them.
# usage: editor_library_open_retouch.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art"
run() { HOME="$work/home" "$editor" --workspace "$ws" --game "$work/no-game" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "ui-click:door_tweak,patience:10,ui-click:tweak_tab_car,ui-click:tweak_row_Dodge Viper RT/10,ui-click:tweak_open,patience:60,title" || fail "Retouch of a car: $(tail -3 "$work/log")"
run "ui-click:door_tweak,patience:10,ui-click:tweak_tab_track,ui-click:tweak_row_AL1,ui-click:tweak_open,patience:60,title" || fail "Retouch of a track: $(tail -3 "$work/log")"
for row in dviper al1; do
    run "ui-click:library_row_$row-tweak,patience:10,ui-click:library_open,status,tweak-status,patience:60,title" || fail "Open of the $row Retouch's row: $(tail -3 "$work/log")"
    grep -q "not found" "$work/log" && fail "Open of the $row Retouch's row: $(grep "not found" "$work/log")"
    # not the status line: a track Retouch opens on Track light, whose photo (refused: no game) writes over it on a slow machine
    grep -q "^tweak $row-tweak:" "$work/log" || fail "the $row Retouch did not open: $(tail -3 "$work/log")"
done

# in one run: after a project has been open and File > Main menu, a track Retouch still opens, from the Retouch list and from My projects (only the data folder's
# path was carried over to the new window's state, not that it is there: every track row was "not available" until Studio was started again)
ws="$work/again"
mkdir -p "$ws"
list() { printf 'ui-click:door_tweak,patience:10,ui-click:tweak_tab_%s,ui-click:tweak_row_%s,ui-click:tweak_open,patience:60,tweak-status' "$1" "$2"; }
card() { printf 'ui-click:library_row_%s-tweak,patience:10,ui-click:library_open,patience:60,tweak-status' "$1"; }
back="main-menu,ui-click:tweak_main,patience:10"   # the main menu comes back on the Retouch list the last one was opened from: its button leads to My projects
run "$(list track CY1),$back,$(list track AL2),$back,$(card cy1),main-menu,$(list car 'Dodge Viper RT/10'),$back,$(card al2)" || fail "a second Retouch: $(tail -5 "$work/log")"
opened=$(sed -n 's/^tweak \([a-z0-9]*-tweak\):.*/\1/p' "$work/log" | tr '\n' ' ')
[ "$opened" = "cy1-tweak al2-tweak cy1-tweak dviper-tweak al2-tweak " ] || fail "a Retouch after another did not open: $opened"

# an Open that is refused says why in a message, not only in the status line
nodata() { HOME="$work/home" "$editor" --workspace "$ws" --game "$work/no-game" --user "$work/u" --cd "$repo/original" --port-data "$work/nodata" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }
nodata "ui-click:library_row_al2-tweak,patience:10,ui-click:library_open,ui-hover:open_error_ok,0.5,print-messages" || fail "a refused Open shows no message: $(tail -5 "$work/log")"
grep -q "Could not open al2-tweak: the game's data/ is not found" "$work/log" || fail "the message does not say why: $(tail -5 "$work/log")"

# the first opening copies the original from the CD, on a slow disk (4 s more here): the window goes on drawing and says so, then the Retouch is open
for pick in "car:Dodge Viper RT/10:dviper" "track:AL1:al1"; do
    kind=${pick%%:*}; rest=${pick#*:}; name=${rest%%:*}; id=${rest#*:}
    ws="$work/slow-$kind"
    mkdir -p "$ws"
    TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:door_tweak,patience:10,ui-click:tweak_tab_$kind,ui-click:tweak_row_$name,ui-click:tweak_open,ui-hover:tweak_opening,0.5,ui-hover:opening_project,0.5,patience:60,tweak-status,print-messages" || fail "a $kind over a slow disk: $(tail -5 "$work/log")"
    grep -q "^tweak $id-tweak:" "$work/log" || fail "the $kind opened over a slow disk is not open: $(tail -5 "$work/log")"
    grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the $kind was opened"
done

# the same from a Library card, whose project is gone (copied again): the middle of the window says so
ws="$work/slow-car"
rm -rf "${ws:?}/cars/dviper"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:library_row_dviper-tweak,patience:10,ui-click:library_open,ui-hover:tweak_opening,0.5,patience:60,tweak-status,print-messages" || fail "a card over a slow disk: $(tail -5 "$work/log")"
grep -q "^tweak dviper-tweak:" "$work/log" || fail "the card opened over a slow disk is not open: $(tail -5 "$work/log")"

# a script whose last step is the Open itself (editor_first_start_flow's) on a slow disk: the run ends only once the copy has been made
ws="$work/slow-last"
mkdir -p "$ws"
TNFS_JOB_SLOW_MS=4000 run "ui-click:door_tweak,patience:10,ui-click:tweak_tab_car,ui-click:tweak_row_Dodge Viper RT/10,ui-click:tweak_open" || fail "Open as the last step: $(tail -3 "$work/log")"
[ -f "$ws/tweaks/dviper-tweak/mod.ini" ] || fail "the run ended before the copy was made: $(ls "$ws" "$ws/tweaks" 2>&1 | head -5)"

[ "$failures" = 0 ] && echo "editor_library_open_retouch: ok"
