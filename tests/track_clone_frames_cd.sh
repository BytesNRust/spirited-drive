#!/bin/sh
# A whole clone with no edit, installed as an added track, draws the frames of the CD track it was made from: the light, the lamps and
# the sky are picked by the card's looks_like, not by the clone's own name. AL1 (a tunnel and lamps), City stage 3 (the city's made light)
# and TR4 (Lost Vegas' built-in sky), in Restomod at night and by day.
# usage: track_clone_frames_cd.sh STUDIO TNFS ORIGINAL_DIR PORT_DATA_DIR
set -u
studio=$1
tnfs=$2
orig=$3
port=$4
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_NO_SEND=1
[ -f "$orig/SIMDATA/MISC/TR4.TRI" ] || { echo "skip: no TR4.TRI in $orig"; exit 77; }
mkdir -p "$work/none"

# shot LIGHT MODS DRIVE STAGE NODE OUT
shot() {
    mkdir -p "$work/user-$1"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user-$1" && printf 'light_time=%s\n' "$1" >>"$work/user-$1/port.cfg"
    TNFS_DRIVE_STAGE=$4 TNFS_START_NODE=$5 "$tnfs" --data "$orig" --mods "$2" --user "$work/user-$1" --drive "$3" --car 5 --racers 1 --node 30 \
        --screenshot "$6" >"$work/log" 2>&1 || { fail "$3 $1: $(tail -5 "$work/log")"; return 1; }
}

# from:stage:the CD root:its node
for one in AL:1:AL1:60 CY:3:CY3:60 TR4:1:TR4:350; do
    IFS=: read -r from stage root node <<EOF
$one
EOF
    low=$(printf %s "$from" | tr 'A-Z' 'a-z')
    k="$work/kit-$from"
    "$studio" track kit --from "$from" --id "my-$low" --stem "MY$from" --out "$k" --data "$orig" --port-data "$port" >"$work/log" 2>&1 || { fail "$from: track kit: $(cat "$work/log")"; continue; }
    grep -qx "looks_like=$low" "$k/mod.ini" || fail "$from: the card has no looks_like=$low: $(cat "$k/mod.ini")"
    "$studio" track build "$k" >"$work/log" 2>&1 || { fail "$from: track build: $(cat "$work/log")"; continue; }
    for light in night day; do
        shot "$light" "$work/none" "$root" 1 "$node" "$work/$root-$light-cd.ppm" || continue
        shot "$light" "$k/build/piece" "my-$low" "$stage" "$node" "$work/$root-$light-clone.ppm" || continue
        cmp -s "$work/$root-$light-cd.ppm" "$work/$root-$light-clone.ppm" || fail "$root $light: the clone's frame is not the CD track's"
    done
    if [ "$root" = TR4 ]; then   # Lost Vegas is raced at night whatever is saved: its day frame is the night's, and only the override draws a day
        cmp -s "$work/$root-night-cd.ppm" "$work/$root-day-cd.ppm" || fail "$root: with day saved the frame is not the night's"
        (export TNFS_LIGHT_TIME=day && shot day "$work/none" "$root" 1 "$node" "$work/$root-forced-day.ppm") || fail "$root: the forced day did not race"
        if cmp -s "$work/$root-night-cd.ppm" "$work/$root-forced-day.ppm"; then fail "$root: the night frame is the forced day's, the night was not drawn"; fi
    elif cmp -s "$work/$root-night-cd.ppm" "$work/$root-day-cd.ppm"; then fail "$root: the night frame is the day's, the night was not drawn"; fi
done
[ "$failures" = 0 ] || exit 1
echo ok
