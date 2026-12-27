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
        TNFS_VIEW=0 TNFS_FRAMES=1 TNFS_LIGHT_TIME="${hour:-day}" "$tnfs" --data "$repo/original" --user "$work/user" --drive CY1 --node 70 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
    test -s "$work/$1.ppm" || { cat "$work/$1.log"; exit 1; }
}

frame sky restomod "$work/masks"
frame plain restomod "$work/nothing"
frame stock stock "$work/masks"
frame stock_plain stock "$work/nothing"
if cmp -s "$work/sky.ppm" "$work/plain.ppm"; then echo "restomod: the mask changes nothing"; exit 1; fi
 # the rear-view mirror's sky too: CY1's mirror on the 1708x960 frame, its upper rows
python3 -I - "$work/sky.ppm" "$work/plain.ppm" <<'PY'
import sys
def mirror(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + 1290):3 * (y * width + 1550)] for y in range(204, 224))
a, b = mirror(sys.argv[1]), mirror(sys.argv[2])
changed = sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))
if changed * 2 < len(a) // 3:
    sys.exit('restomod: the mirror keeps the old sky (%d pixels of %d changed)' % (changed, len(a) // 3))
PY
# at dusk the road takes the sky's own light too
hour=dusk
frame dusk restomod "$work/masks"
frame dusk_plain restomod "$work/nothing"
hour=day
python3 -I - "$work/dusk.ppm" "$work/dusk_plain.ppm" <<'PY'
import sys
def road(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + 700):3 * (y * width + 900)] for y in range(540, 560))
if road(sys.argv[1]) == road(sys.argv[2]):
    sys.exit("restomod: the road keeps the CD's dusk light under the generated sky")
PY
cmp "$work/stock.ppm" "$work/stock_plain.ppm"
grep -q 'generated sky: CY1' "$work"/user/logs/spirited-drive*.log
