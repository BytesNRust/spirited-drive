#!/bin/sh
# usage: gen_sky_race.sh <tnfs> <repository> <scratch dir> sky|sun|tracks   (three tests, each about a third of the frames: one alone came near its timeout)
# The generated sky in a race: Restomod's frame of a CD track shows the painted sky where the horizon picture was sky, by the track's shipped mask
# (data/track_masks/<TRACK>/sky.png), over the noon art; Stock keeps the CD's, and so does TNFS_CD_SKY=1.
set -eu
tnfs=$1 repo=$2 work=$3 part=$4
case $part in sky|sun|tracks) ;; *) echo "part: sky, sun or tracks"; exit 2 ;; esac
rm -rf "${work:?}"
mkdir -p "$work/user" "$work/pref"
for t in AL1 AL2 AL3 CL1 CL2 CL3 CY1 CY2 CY3 TR1 TR2 TR3 TR4 TR5 TR6 TR7; do
    test -s "$repo/data/track_masks/$t/sky.png" || { echo "no sky mask for $t"; exit 1; }
done

frame() {   # frame <name> <profile> <TNFS_CD_SKY>
    rm -f "${work:?}"/user/*.cfg
    printf 'profile=%s\n' "$2" > "$work/user/port.cfg"
    printf 'render_scale=2\nformat=16:9\n%s\n' "${cfg:-}" > "$work/user/$2.cfg"
    env TNFS_CD_SKY="$3" ${art:-TNFS_MIDDAY=1} ${start:+TNFS_START_NODE=$start} TNFS_PREF_DIR="$work/pref" TNFS_NO_SEND=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
        TNFS_VIEW="${view:-0}" TNFS_FRAMES="${frames:-1}" TNFS_LIGHT_TIME="${hour:-day}" "$tnfs" --data "$repo/original" --user "$work/user" --drive "${track:-CY1}" --node "${node:-70}" ${car:+--car "$car"} --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
    test -s "$work/$1.ppm" || { cat "$work/$1.log"; exit 1; }
}

if [ "$part" = sky ]; then

frame sky restomod 0
grep -q 'generated sky: CY1' "$work"/user/logs/spirited-drive*.log || { echo "restomod: no generated sky for CY1"; exit 1; }
frame plain restomod 1
frame stock stock 0
frame stock_plain stock 1
if cmp -s "$work/sky.ppm" "$work/plain.ppm"; then echo "restomod: the sky mask changes nothing"; exit 1; fi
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
# and the clear sky reaches the screen in its few flat colours: a box of open sky above CY1's left sign
python3 -I - "$work/sky.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width = int(size.split()[0])
colours = {pixels[i:i + 3] for y in range(200, 265) for i in range(3 * (y * width + 480), 3 * (y * width + 590), 3)}
if not 2 <= len(colours) <= 16:
    sys.exit('restomod: the clear sky has %d colours' % len(colours))
PY
# City's noon is overcast, near white like the CD's: the same box, on average
python3 -I - "$work/sky.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width = int(size.split()[0])
box = b''.join(pixels[3 * (y * width + 480):3 * (y * width + 590)] for y in range(200, 265))
mean = [sum(box[c::3]) / (len(box) // 3) for c in range(3)]
if min(mean) < 180 or max(mean) - min(mean) > 50:
    sys.exit("restomod: City's noon sky is not the overcast one (mean %s)" % [round(m) for m in mean])
PY
# at night the lamps' halos over the sky end in colours the frame already has: the whole picture keeps near 256 colours (TR7 by its lamps: 342, 426 with the sums kept as they are)
track=TR7
start=400
hour=night
node=60
frame lamps restomod 0
track=
start=
hour=
node=
python3 -I - "$work/lamps.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
colours = len({pixels[i:i + 3] for i in range(0, len(pixels), 3)})
print('colours', colours)
if colours > 380:
    sys.exit('restomod: the night frame has %d colours' % colours)
PY
# and no line of the CD's grey sky stays between the painted sky and the sea: CL1's horizon, where sky and water are both blue
track=CL1
view=2
frame sea restomod 0
view=0
track=
python3 -I - "$work/sea.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width = int(size.split()[0])
grey = sum(pixels[i + 2] - pixels[i] < 45 for y in range(436, 465) for i in range(3 * (y * width + 1500), 3 * (y * width + 1640), 3))
if grey:
    sys.exit('restomod: %d grey pixels on the sea horizon' % grey)
PY
# CL2 and CL3 draw a brown haze over their sea: Restomod shows sky and water meeting, with no brown and no band of ground between them
for coast in CL2 CL3; do
track=$coast
view=2
frame "sea_$coast" restomod 0
view=0
track=
python3 -I - "$work/sea_$coast.ppm" "$coast" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width = int(size.split()[0])
brown = sum(pixels[i + 2] - pixels[i] < 20 for y in range(400, 465) for i in range(3 * (y * width + 1500), 3 * (y * width + 1640), 3))
if brown > 140 * 3:   # a few dots of the dither
    sys.exit('restomod: %s has %d brown pixels on its sea horizon' % (sys.argv[2], brown))
PY
done
# and no band of the hour's flat ground colour under the mirror's horizon: below it the mirror carries the picture's foot on, as the view ahead does
track=CL1
view=1
node=100
frame band restomod 0
view=0
node=
track=
python3 -I - "$work/band.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
# the day's flat ground, and CL1's picture's foot (the sea)
ground = sum(pixels[i:i + 3] in (bytes((96, 100, 84)), bytes((23, 53, 110))) for i in range(0, len(pixels), 3))
if ground > 100:
    sys.exit("restomod: %d pixels of a ground colour: a band at the mirror's horizon" % ground)
PY
# with the door mirrors on, the inside mirror's sky stays where it was (the door's own picture has a sky of its own), and the door's shows one too
track=CL1
cfg=mirrors=inside
frame inner restomod 0
cfg=mirrors=doors
export TNFS_DOOR_MIRRORS=1   # the door mirrors are hidden from players without it
frame doors restomod 0
frame doors_plain restomod 1
unset TNFS_DOOR_MIRRORS
cfg=
track=
python3 -I - "$work/inner.ppm" "$work/doors.ppm" "$work/doors_plain.ppm" <<'PY'
import sys
def box(path, x0, y0, x1, y1):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + x0):3 * (y * width + x1)] for y in range(y0, y1))
def differing(a, b):
    return sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))
inside = (1340, 208, 1540, 240)
moved = differing(box(sys.argv[1], *inside), box(sys.argv[2], *inside))
if moved > 100:
    sys.exit("restomod: the door mirrors move the inside mirror's sky (%d pixels)" % moved)
door = (20, 555, 150, 600)
changed = differing(box(sys.argv[2], *door), box(sys.argv[3], *door))
if changed < 300:
    sys.exit('restomod: the door mirror keeps the CD sky (%d pixels changed)' % changed)
# down to its horizon: no band of the sky's below-the-horizon colour over the sea (the sky's words are bluer than green)
low = box(sys.argv[2], 90, 630, 160, 648)
band = sum(low[i + 2] < low[i + 1] for i in range(0, len(low), 3))
if band > len(low) // 30:
    sys.exit('restomod: the door mirror\'s sky ends above its horizon (%d pixels)' % band)
PY
# at dusk the road takes the sky's own light too
hour=dusk
frame dusk restomod 0
frame dusk_plain restomod 1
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
# at night the picture's land takes the night too: the backdrop left of the signs, chase view
view=2
frame backdrop restomod 0
hour=night
frame backdrop_night restomod 0
hour=day
view=0
python3 -I - "$work/backdrop.ppm" "$work/backdrop_night.ppm" <<'PY'
import sys
def light(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return sum(sum(pixels[3 * (y * width + 360):3 * (y * width + 480)]) for y in range(290, 340))
day, night = light(sys.argv[1]), light(sys.argv[2])
if night * 100 > day * 30:
    sys.exit("restomod: the backdrop keeps the day's light at night (%d%%)" % (100 * night // day))
PY
# a street lamp's halo shows on the generated sky too: CY1's near lamp at night, the sky above it with the halos on and off
view=2 hour=night
frame halo restomod 0
cfg=lamp_halos=0
frame halo_off restomod 0
cfg= view=0 hour=day
python3 -I - "$work/halo.ppm" "$work/halo_off.ppm" <<'PY'
import sys
def sky(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + 258):3 * (y * width + 300)] for y in range(100, 160))
a, b = sky(sys.argv[1]), sky(sys.argv[2])
brighter = sum(sum(a[i:i + 3]) > sum(b[i:i + 3]) + 6 for i in range(0, len(a), 3))
if brighter < 100:
    sys.exit('restomod: no lamp halo on the generated sky (%d pixels brighter)' % brighter)
PY
fi

if [ "$part" = sun ]; then   # the flares, then the track's own evening art and the banked roads

# the dawn sun has its flare, under «Particle effects»: CL1's sun clear in the windscreen, with the row on and off; the mirror has none
track=CL1 node=450 hour=dawn
frame flare restomod 0
cfg=sparks=0
frame flare_off restomod 0
cfg= hour=night
frame moon restomod 0
cfg=sparks=0
frame moon_off restomod 0
cfg= hour=day track=CY1
unset node
python3 -I - "$work/flare.ppm" "$work/flare_off.ppm" "$work/moon.ppm" "$work/moon_off.ppm" <<'PY'
import sys
def box(path, x0, y0, x1, y1):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + x0):3 * (y * width + x1)] for y in range(y0, y1))
def brighter(a, b):
    return sum(sum(a[i:i + 3]) > sum(b[i:i + 3]) + 6 for i in range(0, len(a), 3))
around = (796, 190, 916, 290)   # the sun stands at 856,227
got = brighter(box(sys.argv[1], *around), box(sys.argv[2], *around))
if got < 2000:
    sys.exit('restomod: no flare round the dawn sun (%d pixels brighter)' % got)
mirror = (1290, 204, 1550, 224)
if box(sys.argv[1], *mirror) != box(sys.argv[2], *mirror):
    sys.exit('restomod: the rear-view mirror shows the flare')
if box(sys.argv[3], *around) != box(sys.argv[4], *around):
    sys.exit('restomod: the moon has a flare')
PY
# nor has a sun behind the car's own roof (BYTES-815): a wide dash art that is a roof down past CL1's dawn sun; its ghosts, below the roof, are gone too
mkdir -p "$work/roof"
python3 -I - "$work/roof/P911.png" <<'PY'
import struct, sys, zlib
w, h, roof = 1344, 576, 260
def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
rows = b''.join(b'\0' + (b'\x10\x10\x10\xff' if y < roof else b'\0\0\0\0') * w for y in range(h))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
PY
track=CL1 node=450 hour=dawn car=2 frames=40
frame open restomod 0
cfg=sparks=0
frame open_off restomod 0
export TNFS_DASH_WIDE="$work/roof"
cfg=
frame roof restomod 0
cfg=sparks=0
frame roof_off restomod 0
unset TNFS_DASH_WIDE node car frames
cfg= hour=day track=CY1
grep -q 'wide dash: P911.png' "$work/roof.log" || { echo "restomod: the test's roof was not loaded"; exit 1; }
python3 -I - "$work/open.ppm" "$work/open_off.ppm" "$work/roof.ppm" "$work/roof_off.ppm" <<'PY'
import sys
def ghosts(path):   # the windshield below the roof, on the line from the sun through the frame's middle
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    return b''.join(pixels[3 * (y * width + 780):3 * (y * width + 940)] for y in range(400, 480))
if ghosts(sys.argv[1]) == ghosts(sys.argv[2]):
    sys.exit('restomod: the box holds no ghost of the open sun')
if ghosts(sys.argv[3]) != ghosts(sys.argv[4]):
    sys.exit('restomod: the flare stays with the sun behind the roof')
PY
# nor one behind the middle of the widened rear-view mirror, drawn over the dash after it is composed: CL2's dawn sun, whole behind that middle
track=CL2 node=1310 hour=dawn car=2 frames=40
cfg=fov_adjust=10
frame mirror restomod 0
cfg=$'fov_adjust=10\nsparks=0'
frame mirror_off restomod 0
unset node car frames
cfg= hour=day track=CY1
cmp -s "$work/mirror.ppm" "$work/mirror_off.ppm" || { echo "restomod: the flare stays with the sun behind the mirror's middle"; exit 1; }
# the masks are the noon art's: over the track's own evening art (a race with no light effects) the CD's sky stays
art=TNFS_MIDDAY=0   # the CD's art, the track's own
frame evening restomod 0
frame evening_plain restomod 1
cmp "$work/evening.ppm" "$work/evening_plain.ppm" || { echo "restomod: the noon mask cuts the evening art"; exit 1; }
# a banked road turns the sky with the camera (TR1's bend at node 150, 100 ticks on so the car has taken the road's lean), in Restomod and not in Stock or Restored
banked() {   # banked <name> <profile>: that frame's log says the sky was turned
    rm -rf "${work:?}/user/logs"
    frame "$1" "$2" 0
    grep -q 'sky: turned with the road' "$work"/user/logs/spirited-drive*.log
}
art=TNFS_MIDDAY=1 track=TR1 node=100
export TNFS_START_NODE=150 TNFS_AUTOPILOT=1
banked bank restomod || { echo "restomod: the sky stays level on a banked road"; exit 1; }
if banked bank_stock stock; then echo "stock: the sky turned"; exit 1; fi
unset TNFS_START_NODE TNFS_AUTOPILOT
track=AL1 node=70   # a flat sky in Restored too, on a road with a little bank
banked bank_al restomod || { echo "restomod: AL1's flat sky stays level on a banked road"; exit 1; }
if banked bank_al_restored restored; then echo "restored: the sky turned"; exit 1; fi
unset TNFS_START_NODE TNFS_AUTOPILOT node
track=CY1
fi

if [ "$part" = tracks ]; then

# in the rain and the snow the generated sky is a covered one, grey all over: the CD's picture keeps blue above, and it is not the clear sky
for w in rain snow fog; do
    cfg=weather=rain
    if [ $w = fog ]; then track=; cfg=weather=fog; fi
    if [ $w = snow ]; then track=AL3; cfg=$(printf 'weather=rain\nsnow_weather=1'); fi   # snow is the rain of a snowy track
    frame $w restomod 0
    frame ${w}_plain restomod 1
    python3 -I - "$work/$w.ppm" "$work/${w}_plain.ppm" $w <<'PY'
import sys
def read(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    return int(size.split()[0]), pixels
(width, a), (_, b) = read(sys.argv[1]), read(sys.argv[2])
changed = [i for i in range(0, width * 3 * 400, 3) if a[i:i + 3] != b[i:i + 3]]   # the frame's upper rows
if len(changed) < width * 400 // 20:
    sys.exit('restomod: the %s keeps the CD sky (%d pixels changed)' % (sys.argv[3], len(changed)))
ours = [sum(a[i + c] for i in changed) / len(changed) for c in range(3)]
if max(ours) - min(ours) > 30 or not 30 <= sum(ours) / 3 <= 210:
    sys.exit('restomod: the covered sky of the %s is no grey one (%d %d %d)' % (sys.argv[3], *ours))
# the fog's is almost plain: blocks of sky alone (every pixel the sky's) differ little from their neighbour
if sys.argv[3] == 'fog':
    mask = set(changed)
    steps = []
    for y in range(0, 384, 16):
        row = []
        for x in range(0, width - 15, 16):
            at = [3 * ((y + j) * width + x + i) for j in range(16) for i in range(16)]
            row.append(sum(a[i + 1] for i in at) / 256 if all(i in mask for i in at) else None)
        steps += [abs(p - q) for p, q in zip(row, row[1:]) if p is not None and q is not None]
    print('fog sky: %d pairs, mean step %.2f' % (len(steps), sum(steps) / max(1, len(steps))))
    if len(steps) < 100 or sum(steps) / len(steps) > 0.35:   # the other weathers clouds give about 0.7
        sys.exit('restomod: the fog\'s sky is not an almost plain one')
# and the rear-view mirror shows that sky too (CY1's mirror on the 1708x960 frame, its upper rows)
if sys.argv[3] == 'rain':
    box = [3 * (y * width + x) for y in range(204, 224) for x in range(1290, 1550)]
    moved = [i for i in box if a[i:i + 3] != b[i:i + 3]]
    if len(moved) * 3 < len(box):
        sys.exit('restomod: the mirror keeps the CD sky in the rain (%d pixels of %d changed)' % (len(moved), len(box)))
    ours = [sum(a[i + c] for i in moved) / len(moved) for c in range(3)]
    if max(ours) - min(ours) > 30:
        sys.exit('restomod: the mirror\'s covered sky is no grey one (%d %d %d)' % tuple(ours))
PY
done
unset track
cfg=
# the picture stands where it stands at noon, whatever sky the track had at that hour: TR1's skyline at dawn and by day
art=TNFS_MIDDAY=1 track=TR1
frame noon_sky restomod 0
hour=dawn
frame dawn_sky restomod 0
hour=day track=CY1
python3 -I - "$work/noon_sky.ppm" "$work/dawn_sky.ppm" <<'PY'
import sys
def skyline(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    width = int(size.split()[0])
    height = int(size.split()[1])
    out = []
    for x in range(0, width, 8):
        for y in range(height // 4, height // 2):
            r, g, b = pixels[3 * (y * width + x):3 * (y * width + x) + 3]
            if r > b + 70 and r > g + 20:   # the mesa's orange
                break
        out.append(y)
    return out
noon, dawn = skyline(sys.argv[1]), skyline(sys.argv[2])
same = sum(abs(a - b) <= 4 for a, b in zip(noon, dawn))
if same * 100 < len(noon) * 70:
    sys.exit("restomod: TR1's backdrop moves at dawn (%d of %d columns in place)" % (same, len(noon)))
PY
# TR7's mirrored noon picture is the other one turned left to right: it takes a mask of its own
art=TNFS_MIDDAY=1 track=TR7
export TNFS_MIRROR=1
frame mirrored restomod 0
unset TNFS_MIRROR
grep -q 'generated sky: TR7 cut by sky_mirror' "$work"/user/logs/spirited-drive*.log || { echo "restomod: mirrored TR7 keeps the unmirrored mask"; exit 1; }
# at dawn the covered sky of the rain is a warm grey: red over green over blue, and far less saturated than the CD's rain sky (orange brown)
hour=dawn cfg=weather=rain track=CL1
frame dawn_rain restomod 0
frame dawn_rain_plain restomod 1
hour=day cfg= track=CY1
python3 -I - "$work/dawn_rain.ppm" "$work/dawn_rain_plain.ppm" <<'PY'
import sys
def read(path):
    _, size, _, pixels = open(path, 'rb').read().split(b'\n', 3)
    return int(size.split()[0]), pixels
(width, a), (_, b) = read(sys.argv[1]), read(sys.argv[2])
changed = [i for i in range(0, width * 3 * 400, 3) if a[i:i + 3] != b[i:i + 3]]
def mean(p):
    return [sum(p[i + c] for i in changed) / max(1, len(changed)) for c in range(3)]
ours, cd = mean(a), mean(b)
saturation = lambda m: (max(m) - min(m)) / max(1.0, max(m))
print('dawn rain: sky %d %d %d, the CD sky %d %d %d' % (*ours, *cd))
if len(changed) < width * 400 // 20 or not ours[0] > ours[1] > ours[2] or saturation(ours) > 0.6 * saturation(cd):
    sys.exit("restomod: the rain's covered sky at dawn is not a warm grey")
PY
# Lost Vegas' black city, the flat rows at the foot of TR4's picture, is land: no sky between the mountains and the road
track=TR4 view=2 node=70
frame vegas restomod 0
view=0 node= track=CY1
python3 -I - "$work/vegas.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width, height = map(int, size.split())
blue = 0
for y in range(height * 36 // 100, height * 47 // 100):
    for x in range(width * 2 // 5, width * 3 // 5):
        r, g, b = pixels[3 * (y * width + x):3 * (y * width + x) + 3]
        blue += b > 150 and b > r + 30
print('vegas: %d sky pixels under the mountains' % blue)
if blue > 3000:   # a few hundred are the signs and lamps; the hole was 25000
    sys.exit("restomod: the sky shows through Lost Vegas' black city")
PY
# Lost Vegas is always the night, whatever time the race carries (the menus offer none there): its painted sky is never a blue day
python3 -I - "$work/vegas.ppm" <<'PY'
import sys
_, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
width, height = map(int, size.split())
day = 0
for y in range(height // 4, height * 45 // 100):
    for x in range(width // 4, width * 3 // 4):
        r, g, b = pixels[3 * (y * width + x):3 * (y * width + x) + 3]
        day += b > 120 and b > r + 30
print('vegas: %d pixels of day sky' % day)
if day > 4000:
    sys.exit("restomod: Lost Vegas has a day sky")
PY
# the mist at the hills' foot: Vertigo Ridge's race takes it, Lost Vegas' does not
art=TNFS_MIDDAY=1 view=0 track=TR3
frame ridge restomod 0
grep -q 'generated sky: TR3 hazed' "$work"/user/logs/spirited-drive*.log || { echo "restomod: no mist on Vertigo Ridge's hills"; exit 1; }
if grep -q 'generated sky: TR4 hazed' "$work"/user/logs/spirited-drive*.log; then echo "restomod: mist on Lost Vegas"; exit 1; fi
fi
