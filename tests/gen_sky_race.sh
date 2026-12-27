#!/bin/sh
# usage: gen_sky_race.sh <tnfs> <repository> <scratch dir>
# The generated sky in a race: with a mask for the track (TNFS_SKY_MASKS), Restomod's frame shows the painted sky where the horizon picture was sky; Stock
# keeps the CD's, and so does a track with no mask.
set -eu
tnfs=$1 repo=$2 work=$3
rm -rf "${work:?}"
mkdir -p "$work/user" "$work/pref" "$work/masks"
# CY1's horizon picture is 640x111: all sky
{ printf 'P5\n640 111\n255\n'; head -c 71040 /dev/zero; } > "$work/masks/CY1.pgm"

frame() {   # frame <name> <profile> <masks dir>
    rm -f "${work:?}"/user/*.cfg
    printf 'profile=%s\n' "$2" > "$work/user/port.cfg"
    printf 'render_scale=2\nformat=16:9\n' > "$work/user/$2.cfg"
    env TNFS_SKY_MASKS="$3" TNFS_PREF_DIR="$work/pref" TNFS_NO_SEND=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
        TNFS_VIEW=0 TNFS_FRAMES=1 "$tnfs" --data "$repo/original" --user "$work/user" --drive CY1 --node 70 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
    test -s "$work/$1.ppm" || { cat "$work/$1.log"; exit 1; }
}

frame sky restomod "$work/masks"
frame plain restomod "$work/nothing"
frame stock stock "$work/masks"
frame stock_plain stock "$work/nothing"
if cmp -s "$work/sky.ppm" "$work/plain.ppm"; then echo "restomod: the mask changes nothing"; exit 1; fi
cmp "$work/stock.ppm" "$work/stock_plain.ppm"
grep -q 'generated sky: CY1' "$work"/user/logs/spirited-drive*.log
