#!/bin/sh
# police_car (Restomod): a head to head whose police car looks like an added police car (mod.ini police=yes: the Viper's files under the
# stem COPCAR); the original without the setting and in Stock. The replay of the race keeps the look and plays it whatever is picked now.
# usage: police_car_race.sh TNFS ORIGINAL_DIR STUDIO. Exit 77 (skipped) without the CD's data.
set -u
tnfs=$1
orig=$2
studio=$3
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
# a failure also says which check it was and how the last run went, in GATE-LOG lines (tests/gate_note.sh)
. "$(dirname "$0")/gate_note.sh"
rc=0
fail() {
    echo "FAIL: $*" >&2; failures=$((failures + 1))
    gate_note police_car_race "$*" "$rc" "$work/err"
}
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_NO_SEND=1

piece=$work/piece
mkdir -p "$piece/SIMDATA/CARFAMS" "$piece/SIMDATA/CARSPECS"
printf 'id=cop-car\nname=Cop Car\nversion=1\ntype=car\nstem=COPCAR\nshort_name=COP\nsound_from=viper\ndash_from=viper\npolice=yes\n' > "$piece/mod.ini"
cp "$orig/SIMDATA/CARFAMS/DVIPER.CFM" "$piece/SIMDATA/CARFAMS/COPCAR.CFM"
cp "$orig/SIMDATA/CARFAMS/DVIPER.PDN" "$piece/SIMDATA/CARFAMS/COPCAR.PDN"
cp "$orig/SIMDATA/CARSPECS/DVIPER.PBS" "$piece/SIMDATA/CARSPECS/COPCAR.PBS"
"$studio" car card "$piece" --generic >/dev/null || { fail "no card.png for the piece"; exit 1; }

# The smallest picture: nothing here looks at it, and at Restomod's defaults a slow sanitizer runner did not finish the replay in time
small='render_scale=1\nformat=4:3\nview_ultra=0\n'
# a player folder in mode $1 with police_car=$2 in the mode's file, fresh
user_in() {
    [ -d "$work/user" ] && find "$work/user" -delete
    mkdir -p "$work/user" && echo "profile=$1" > "$work/user/port.cfg"
    printf "${small}police_car=%s\n" "$2" > "$work/user/$1.cfg"
}
# a head to head ($1 names the run); its log in $work/$1.log
race() {
    gate_start
    TNFS_VERBOSE=1 timeout -k 5 120 "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive CY1 --car 0 --racers 2 --type 1 --node 60 \
        --screenshot "$work/$1.ppm" >/dev/null 2>"$work/err"
    rc=$?; [ "$rc" -eq 0 ] || fail "$1, did not race: $(cat "$work/err")"
    cp "$work/user/logs/spirited-drive.log" "$work/$1.log"
}
looks() { grep -q "race car: slot 2 is $2\$" "$work/$1.log" || fail "$1, the police car is not $2: $(grep 'race car:' "$work/$1.log")"; }

user_in restomod cop-car; race one; looks one COPCAR
grep -q "race car: slot 2 wheels turn$" "$work/one.log" || fail "one, the police car has no wheels: $(grep 'race car:' "$work/one.log")"
user_in restomod random; race random; looks random COPCAR
user_in restomod ""; race default; looks default CopMust
user_in restomod gone; race gone; looks gone CopMust
user_in stock cop-car; race stock; looks stock CopMust

# a track's own police cars (mod.ini police_car): Default wears one of them (no added track is raced outside Restomod)
# (--mods takes one piece, so both are installed and an edition names them)
road=$work/road
printf 'section 24\nsection 40 turn=90 grade=3 bank=6 width=50\nsection 30 turn=-120 grade=-3 bank=-6\nsection 30 bank=0 grade=0 width=40\n' > "$work/loop.trk"
"$studio" track new "$work/loop.trk" --template AL1 --piece --id cop-road --stem COPRD --out "$road" --data "$orig" >"$work/new.log" 2>&1 ||
    { fail "track new: $(cat "$work/new.log")"; exit 1; }
printf 'police=yes\npolice_car=gone,cop-car\n' >> "$road/mod.ini"
"$studio" mod pack "$piece" "$work/cop-car.zip" >"$work/pack.log" 2>&1 && "$studio" mod pack "$road" "$work/cop-road.zip" >>"$work/pack.log" 2>&1 ||
    { fail "mod pack: $(cat "$work/pack.log")"; exit 1; }
user_in restomod ""
for zip in cop-car cop-road; do "$tnfs" --data "$orig" --user "$work/user" --install "$work/$zip.zip" >"$work/err" 2>&1 || fail "install of $zip: $(cat "$work/err")"; done
mkdir -p "$work/user/editions"
printf 'name=Police\ncars=cop-car,viper\ntracks=cop-road\n' > "$work/user/editions/police.ini"
echo "edition=police" >> "$work/user/restomod.cfg"
gate_start
TNFS_VERBOSE=1 timeout -k 5 120 "$tnfs" --data "$orig" --user "$work/user" --drive cop-road --car 0 --racers 2 --type 1 --node 60 \
    --screenshot "$work/track.ppm" >/dev/null 2>"$work/err"
rc=$?; [ "$rc" -eq 0 ] || fail "track, did not race: $(tail -5 "$work/err")"
cp "$work/user/logs/spirited-drive.log" "$work/track.log"
looks track COPCAR

# the replay: a head to head given up from the pause menu, played back with the setting at Default
user_in restomod cop-car
given_up='0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:race_keys:90,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=segment:120,300:ENTER,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:music close:60'
gate_start
TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT=$given_up \
    timeout -k 5 300 "$tnfs" --data "$orig" --mods "$piece" --user "$work/user" --drive CY1 --car 0 --racers 2 --type 1 >/dev/null 2>"$work/err"
rc=$?; [ "$rc" -eq 0 ] || fail "the race for the replay: $(tail -3 "$work/err")"
[ -s "$work/user/replays/Replay.rpl" ] || fail "no Replay.rpl: $(ls "$work/user/replays" 2>&1)"
printf "${small}police_car=\n" > "$work/user/restomod.cfg"
rm -f "$work/user/logs/spirited-drive.log"
gate_start
TNFS_CLOCK_RATE=8 TNFS_REPLAY_EXIT=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
    TNFS_INPUT_SCRIPT='0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=300:240,300:ESC' \
    timeout -k 5 300 "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --replay "$work/user/replays/Replay.rpl" >/dev/null 2>"$work/err"
rc=$?; [ "$rc" -eq 0 ] || fail "the replay did not play: $(tail -3 "$work/err")"
cp "$work/user/logs/spirited-drive.log" "$work/replay.log"
looks replay COPCAR

exit $((failures > 0))
