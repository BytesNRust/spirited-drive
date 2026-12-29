#!/bin/bash
# wipers: on by default in Restomod (unset draws the frame of 1; in Restored unset is 0); 1 in rain draws the sweeping blades and hides the art's own, so the frame changes; 1 in the dry
# is the frame as it was (the blades parked in the art, nothing drawn), unless the car has its own drawings (BYTES-482): those are parked on the glass.
# (the 640x480 path too)
# usage: wipers.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -d "$DATA/GAMEDATA" ] || { echo "skip (no $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT   # its run dir goes with it; kept only on a failure with TNFS_KEEP_RUN=1
mkdir -p "$WORK/mods" "$WORK/user"
UW=$WORK/user
printf 'profile=restomod\nlight_effects=1\n' > "$WORK/user/port.cfg"

MODS=$WORK/mods
# the Gate's log is public and prints no test output: a failure says which check, how far apart the two frames are and what the runs' logs say, in GATE-LOG lines (tests/gate_note.sh)
. "$REPO/tests/gate_note.sh"
shot() {   # the setting's value ("" = unset), the weather, the name
    local e=(); [ -n "$1" ] && e=(TNFS_WIPERS=$1)
    gate_start
    (cd "$REPO" && env ${e[@]+"${e[@]}"} TNFS_WEATHER=$2 TNFS_LIGHT_TIME=day TNFS_VIEW=0 TNFS_FRAMES=20 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        timeout -k 5 200 "$TNFS" --data "$DATA" --user "$UW" --mods "$MODS" --drive TR1 --type 0 --car 2 --node 30 --screenshot "$WORK/$3.ppm" > "$WORK/$3.log" 2>&1)
    local rc=$?
    [ -s "$WORK/$3.ppm" ] || { echo "FAIL: no frame for '$1' in $2"; gate_note wipers "no frame $3" "$rc" "$WORK/$3.log"; exit 1; }
}
fail() {   # the check's words, then the two frames it compared (or none)
    echo "FAIL: $1"
    if [ $# -ge 3 ]; then
        echo "GATE-LOG: wipers: $1, $2 and $3 differ in $(cmp -l "$WORK/$2.ppm" "$WORK/$3.ppm" | wc -l | tr -d ' ') bytes"
        gate_note wipers "$2" 0 "$WORK/$2.log"
        gate_note wipers "$3" 0 "$WORK/$3.log"
    else
        echo "GATE-LOG: wipers: $1"
    fi
    exit 1
}

shot "" rain rain_unset
shot 0 rain rain_off
shot 1 rain rain_on
shot 0 clear dry_off
shot 1 clear dry_on
cmp -s "$WORK/rain_unset.ppm" "$WORK/rain_on.ppm" || fail "Restomod does not default the setting on" rain_unset rain_on
cmp -s "$WORK/rain_off.ppm" "$WORK/rain_on.ppm" && fail "the setting at 1 changes nothing in rain" rain_off rain_on
cmp -s "$WORK/dry_off.ppm" "$WORK/dry_on.ppm" || fail "the setting at 1 changes the frame in the dry" dry_off dry_on
# the 640x480 path (the exe's: the restored profile, no render scale): the blades sweep there too
mkdir -p "$WORK/user_narrow"
printf 'profile=restored\n' > "$WORK/user_narrow/port.cfg"
UW=$WORK/user
USER_SAVE=$UW; UW=$WORK/user_narrow
shot "" rain n_unset; shot 0 rain n_off; shot 1 rain n_on
UW=$USER_SAVE
cmp -s "$WORK/n_unset.ppm" "$WORK/n_off.ppm" || fail "640x480: the setting at 0 changes the frame" n_unset n_off
cmp -s "$WORK/n_off.ppm" "$WORK/n_on.ppm" && fail "640x480: the setting at 1 changes nothing in rain" n_off n_on
# BYTES-482: a car with drawings in the player's dash_wide folder has them swept in the lines' place, and parked in the dry too; with the setting at 0 neither
own_drawings() {   # the user folder that gets them
    mkdir -p "$1/dash_wide"
    for c in "$REPO"/data/dash_wide/*.txt; do
        local stem; stem=$(basename "$c" .txt)
        printf 'wiper=640 440 860 420 690 280\n' > "$1/dash_wide/$stem.txt"
        cp "$REPO/tests/data/wiper_side.png" "$1/dash_wide/${stem}_wiper_side.png"
    done
}
own_drawings "$UW"
shot 1 rain rain_drawn; shot 1 clear dry_drawn; shot 0 clear dry_drawn_off
cmp -s "$WORK/rain_on.ppm" "$WORK/rain_drawn.ppm" && fail "the car's own wiper drawings change nothing in rain" rain_on rain_drawn
cmp -s "$WORK/dry_off.ppm" "$WORK/dry_drawn.ppm" && fail "the car's own wiper drawings are not parked on the screen in the dry" dry_off dry_drawn
cmp -s "$WORK/dry_off.ppm" "$WORK/dry_drawn_off.ppm" || fail "the setting at 0 changes the frame in the dry, drawings or not" dry_off dry_drawn_off
own_drawings "$WORK/user_narrow"
UW=$WORK/user_narrow
shot 0 clear n_dry_off; shot 1 clear n_dry_drawn
cmp -s "$WORK/n_dry_off.ppm" "$WORK/n_dry_drawn.ppm" && fail "640x480: the drawings are not parked on the screen in the dry" n_dry_off n_dry_drawn
# the same drawings shipped by a mod (BYTES-482 step 2): as the player's folder, with none there
mkdir -p "$WORK/user_mod"
cp "$WORK/user/port.cfg" "$WORK/user_mod/port.cfg"
printf 'id=wipe\nname=Wipe\nversion=1\ntype=tweak\n' > "$WORK/mod.ini"
mkdir -p "$WORK/wipe/dash_wide" && mv "$WORK/mod.ini" "$WORK/wipe/"
own_drawings "$WORK/wipe"
UW=$WORK/user_mod; MODS=$WORK/wipe
shot 1 clear mod_dry
cmp -s "$WORK/dry_drawn.ppm" "$WORK/mod_dry.ppm" || fail "a mod's drawings are not drawn as the player's own are" dry_drawn mod_dry
grep -q 'wipers:\|left out' "$WORK/mod_dry.log" && { grep 'wipers:\|left out' "$WORK/mod_dry.log"; fail "the mod's files are refused"; }
echo PASS
