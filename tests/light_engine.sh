#!/bin/sh
# usage: light_engine.sh <tnfs> <repository> <scratch dir>
# The new light engine's seam in a race: port.cfg's light_engine=2 is what the race draws with, its own walls' light by the sun, and
# Stock keeps the old one whatever is asked.
set -eu
tnfs=$1 repo=$2 work=$3
rm -rf "${work:?}"
mkdir -p "$work/user" "$work/pref"

frame() {   # frame <name> <port.cfg's lines> <engine the log must name> [TNFS_LIGHT_ENGINE]
    rm -rf "${work:?}"/user/*.cfg "${work:?}/user/logs"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf '%b' "$2" >> "$work/user/port.cfg"
    env TNFS_LIGHT_ENGINE="${4:-}" TNFS_PREF_DIR="$work/pref" TNFS_NO_SEND=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
        TNFS_FRAMES="${frames:-1}" TNFS_LIGHT_TIME="${time:-day}" TNFS_SUN_SHADOW="${sun:-}" TNFS_HEADLIGHTS_OFF="${off:-0}" TNFS_LIGHT_ROWS_DUMP="$work/$1.rows" "$tnfs" --data "$repo/original" --user "$work/user" --drive ${track:-CY2} ${entry:---node 70} --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
    test -s "$work/$1.ppm" || { cat "$work/$1.log"; exit 1; }
    grep -qh "light engine: $3" "$work"/user/logs/spirited-drive*.log || { echo "$1: the race does not draw with engine $3"; exit 1; }
}

frame old 'profile=restomod\n' 1
frame new 'profile=restomod\nlight_engine=2\n' 2
# phase 2: engine 2 makes the list of the fixed lights (CY2's tunnel lamps) for the race; engine 1 makes none
grep -qh "light field: [1-9][0-9]* fixed lights" "$work"/user/logs/spirited-drive*.log || { echo "engine 2: no list of the fixed lights"; exit 1; }
frame old 'profile=restomod\n' 1
if grep -qh "light field: .* fixed lights" "$work"/user/logs/spirited-drive*.log; then echo "engine 1 makes a list of lights"; exit 1; fi
# (the shadows under the sign portals are only in its own file, `brightness` lines: they are left out here)
mkdir -p "$work/bare/data/track_light"
grep -q '^  brightness 1581 1581 ' "$repo/data/track_light/CY2.engine2.txt" || { echo "CY2 has no portal shadow to leave out"; exit 1; }
sed '/^  brightness 158[147] /d' "$repo/data/track_light/CY2.engine2.txt" > "$work/bare/data/track_light/CY2.engine2.txt"
(cd "$work/bare" && frame new 'profile=restomod\nlight_engine=2\n' 2)
# engine 2 lights the upright points of the open road itself (the sky and the sun): nothing else of the rows changes
awk 'NR == FNR { for (i = 3; i <= NF; i++) old[$2, i] = $i; next }
     { for (i = 3; i <= NF; i++) if (old[$2, i] != $i) { p = i - 3; if (i == NF || $NF == 1 || p == 0 || p == 1 || p == 6) bad++; else walls++ } }
     END { if (bad || !walls) { printf "engine 2: %d wall points relit, %d other values changed\n", walls, bad; exit 1 } }' "$work/old.rows" "$work/new.rows"
# with no sun it draws what engine 1 draws, but for the open road's dark textures: the file's `open` lines level those with their lit twins
sun=0 frame old 'profile=restomod\n' 1
sun=0 frame levelled 'profile=restomod\nlight_engine=2\n' 2
mkdir -p "$work/plain/data/track_light"
sed '/^texture_gain .* open$/d' "$repo/data/track_light/CY2.engine2.txt" > "$work/plain/data/track_light/CY2.engine2.txt"
(cd "$work/plain" && sun=0 frame hues 'profile=restomod\nlight_engine=2\n' 2)
# (the road's greys keep their hue with engine 2 only: the tables' are off here, so what is compared is the light)
(cd "$work/plain" && export TNFS_ROAD_HUE=0 && sun=0 frame new 'profile=restomod\nlight_engine=2\n' 2)
# (and but for the track's greys, which stay grey where the old light takes a coloured entry of the screen's: few pixels, each a near colour; a change of the light moves far more)
python3 -I -c 'import sys
a, b = (open(f, "rb").read().split(b"\n", 3)[3] for f in sys.argv[1:3])
n = len(a) // 3; moved = [max(abs(a[i + k] - b[i + k]) for k in range(3)) for i in range(0, 3 * n, 3) if a[i:i + 3] != b[i:i + 3]]
share = 100 * len(moved) / n; print("engine 2 with no sun: %.2f %% of the pixels differ, by %d at most" % (share, max(moved, default=0)))
sys.exit(len(a) != len(b) or share > 1.5 or max(moved, default=0) > 24)' "$work/old.ppm" "$work/new.ppm" || { echo "engine 2 changes the picture"; exit 1; }
if cmp -s "$work/new.ppm" "$work/hues.ppm"; then echo "engine 2: the road's greys do not keep their hue"; exit 1; fi
if cmp -s "$work/hues.ppm" "$work/levelled.ppm"; then echo "engine 2: the open road's dark textures are not levelled"; exit 1; fi
frame stock 'profile=stock\nlight_engine=2\n' 1 2
# TR2's straight past the grandstand (80-110) is open road, though the track's own marks call 88-102 a tunnel: no node there has a tunnel's rows (a lit foot, both wall points above it 0), which would draw it with the lamps' colour
for t in dawn day dusk night; do
    (track=TR2 time=$t; frame "tr2_$t" 'profile=restomod\nlight_engine=2\n' 2)   # a subshell: set before a function, the two would stay for the checks below
    awk -v t="$t" '$2 >= 80 && $2 <= 110 { n++; if ($NF == 1 || ($5 > 0 && $7 + $8 == 0) || ($10 > 0 && $12 + $13 == 0)) { print "TR2 " t ": tunnel rows on open road: " $0; bad = 1 } } END { exit bad || n != 31 }' "$work/tr2_$t.rows" ||
        { echo "engine 2: TR2's open road is lit as a tunnel"; exit 1; }
done
# phase 3: in a tunnel engine 2 draws with tables of the light's own colour; engine 1 makes none
TNFS_START_NODE=665 entry='--entry 120' frame hue 'profile=restomod\nlight_engine=2\n' 2
grep -qh "light hue: tables made" "$work"/user/logs/spirited-drive*.log || { echo "engine 2: no tables of the light's colour in a tunnel"; exit 1; }
# and the race says once how full their cache was and how many sets were put out of it
[ "$(cat "$work"/user/logs/spirited-drive*.log | grep -c "light hue: [1-9][0-9]* of 64 table sets used, [0-9][0-9]* replaced")" = 1 ] || { echo "engine 2: the race does not say once how full the colours' tables were"; exit 1; }
# the fixtures' textures too: a ceiling with lamps takes the light's colour, not the time's
grep -qh "light hue: lamp tables made" "$work"/user/logs/spirited-drive*.log || { echo "engine 2: the lamp textures keep the time's colour in a tunnel"; exit 1; }
TNFS_START_NODE=665 entry='--entry 120' frame hue_old 'profile=restomod\n' 1
if grep -qh "light hue" "$work"/user/logs/spirited-drive*.log; then echo "engine 1 makes hue tables"; exit 1; fi
# phase 4: the headlights act in a tunnel drawn with the light's own colour, as in the old light: the road ahead is lighter with them than without
road() { python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3); w, h = map(int, d[1].split()); px = d[3]
v = [px[(y * w + x) * 3 + k] for y in range(int(h * .55), int(h * .75)) for x in range(int(w * .3), int(w * .7)) for k in range(3)]
print(round(100 * sum(v) / len(v)))' "$1"; }
# at night the beam lights a tunnel's road, and no more than the open road (it added half as much again: towards full daylight, not the night's own light), from the race's first frame; in a lit tunnel it is weaker on purpose
beam_adds() { track=AL1 time=night TNFS_START_NODE=$1 TNFS_VIEW=2 entry='--entry 120'; export TNFS_START_NODE TNFS_VIEW   # the near chase view
    off=1 frame beam_off 'profile=restomod\nlight_engine=2\n' 2 >&2; frame beam_on 'profile=restomod\nlight_engine=2\n' 2 >&2
    echo $(($(road "$work/beam_on.ppm") - $(road "$work/beam_off.ppm"))); }
inside=$(beam_adds 1602) outside=$(beam_adds 1700)
echo "AL1 at night, added by the headlights: $inside in the tunnel, $outside on the open road (x100)"
[ "$inside" -gt 100 ] && [ "$inside" -le "$outside" ] || { echo "engine 2: at night the headlights do not light a tunnel, or light it more than the road outside"; exit 1; }
for e in old new; do
    line='profile=restomod\n'
    [ $e = old ] || line='profile=restomod\nlight_engine=2\n'
    n=1; [ $e = old ] || n=2
    TNFS_START_NODE=665 entry='--entry 120' frame ${e}_lit "$line" $n
    off=1; TNFS_START_NODE=665 entry='--entry 120' frame ${e}_unlit "$line" $n; off=0
    lit=$(road "$work/${e}_lit.ppm") unlit=$(road "$work/${e}_unlit.ppm")
    echo "$e light: road $unlit without headlights, $lit with (x100)"
    [ "$lit" -gt $((unlit + 30)) ] || { echo "$e light: the headlights do not light the tunnel's road"; exit 1; }
done
# by day the beam takes half of a tunnel's colour: the road under it is as amber as the tunnel, not grey up to a cut (a white beam made its red over its blue 7 % of its light, this one 25 %)
warm=$(TNFS_START_NODE=665 TNFS_VIEW=2 entry='--entry 120'; export TNFS_START_NODE TNFS_VIEW
    frame day_beam 'profile=restomod\nlight_engine=2\n' 2 >&2
    python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3); w, h = map(int, d[1].split()); px = d[3]
v = [px[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(int(h * .6), int(h * .8)) for x in range(int(w * .62), int(w * .75))]   # the lane beside the car
print(round(100 * sum(t[0] - t[2] for t in v) / sum(map(sum, v))))' "$work/day_beam.ppm")
echo "CY2 665 by day, under the beam: red over blue by $warm % of the light"
[ "$warm" -ge 12 ] || { echo "engine 2: by day the headlights take the colour out of a tunnel's road"; exit 1; }
# the colour of a tunnel's light is chosen pixel by pixel: no step of colour across the lane where two polygons meet (one colour a polygon made a step of 9.4 at City 2's node 665 at night, this one's worst is 2.1)
cut=$(TNFS_START_NODE=665 TNFS_VIEW=2 time=night entry='--entry 120'; export TNFS_START_NODE TNFS_VIEW
    frame night_cut 'profile=restomod\nlight_engine=2\n' 2 >&2
    python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3); w, h = map(int, d[1].split()); px = d[3]
def band(y):
    t = [px[(j * w + x) * 3:(j * w + x) * 3 + 3] for j in range(y, y + 6) for x in range(int(w * .64), int(w * .74))]
    r, g, b = [sum(c[k] for c in t) for k in range(3)]
    return 1000 * (r - g) / (r + g + b), 1000 * (r - b) / (r + g + b)
print(round(max(abs(p - q) for y in range(int(h * .6), int(h * .86)) for p, q in zip(band(y), band(y + 6)))))' "$work/night_cut.ppm")
echo "CY2 665 at night: the road's sharpest step of colour from one row to the next is $cut (x10)"
[ "$cut" -le 40 ] || { echo "engine 2: a straight cut of colour across a tunnel's road"; exit 1; }
# and the tunnel's Light still shows under the beam: a brighter tunnel is a brighter road with the headlights on
for l in 20 90; do
    mkdir -p "$work/l$l/data/track_light"
    sed -E "s/^([[:space:]]*tunnel_look 592 767) ([0-9]+ )?([0-9a-f]{6})/\1 $l \3/" "$repo/data/track_light/CY2.txt" > "$work/l$l/data/track_light/CY2.txt"
    grep -q "tunnel_look 592 767 $l " "$work/l$l/data/track_light/CY2.txt" || { echo "CY2's tunnel 592-767 has no colour line to set"; exit 1; }
    (cd "$work/l$l" && TNFS_START_NODE=665 entry='--entry 120' frame light$l 'profile=restomod\nlight_engine=2\n' 2)
done
dim=$(road "$work/light20.ppm") bright=$(road "$work/light90.ppm")
echo "under the beam: road $dim at Light 20, $bright at Light 90 (x100)"
[ "$bright" -gt $((dim + 30)) ] || { echo "the tunnel's Light does not show under the headlights"; exit 1; }
# phase 4: by day in a tunnel every car's headlights are in the sum, a rival's too, not the player's only
TNFS_RIVAL_BEHIND=-4 TNFS_START_NODE=665 frames=8 entry='--entry 120 --racers 2' frame rival 'profile=restomod\nlight_engine=2\n' 2
grep -qh "light field: headlights of 2 cars by day" "$work"/user/logs/spirited-drive*.log || { grep -h "lamps:\|headlights\|RIVAL" "$work"/user/logs/spirited-drive*.log | tail; echo "engine 2: a rival's headlights are not in the tunnel's light"; exit 1; }
# and the pool is in any dark place: at dusk the shaded open road of node 997 takes the headlights with engine 2 (the old light has none there)
for o in 0 1; do
    off=$o; time=dusk TNFS_START_NODE=997 entry='--entry 10' frame shade$o 'profile=restomod\nlight_engine=2\n' 2
done
off=0
lit=$(road "$work/shade0.ppm") unlit=$(road "$work/shade1.ppm")
echo "open road in shade at dusk: $unlit without headlights, $lit with (x100)"
[ "$lit" -gt $((unlit + 30)) ] || { echo "engine 2: no pool on the shaded open road"; exit 1; }
# a `lamp` line over a tunnel is out in the open (it enters by the mouth, not through the roof) unless it says `inside`
for where in outdoor inside; do
    mkdir -p "$work/$where/data/track_light"
    [ $where = inside ] && word=' inside' || word=
    awk -v line="lamp 991 150$word" '{print} /^time N/{print line}' "$repo/data/track_light/CY2.txt" > "$work/$where/data/track_light/CY2.txt"
    (cd "$work/$where" && TNFS_START_NODE=990 time=night entry='--entry 120' frame "$where" 'profile=restomod\nlight_engine=2\n' 2)
done
if cmp -s "$work/outdoor.ppm" "$work/inside.ppm"; then echo "engine 2: a lamp over a tunnel lights it through the roof"; exit 1; fi
# at night a tunnel with Gradient 0 is a straight cut: the road before its mouth is no brighter than without the tunnel
mouth_road() { python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3); w, h = map(int, d[1].split()); px = d[3]
v = [px[(y * w + x) * 3 + k] for y in range(int(h * .57), int(h * .65)) for x in range(int(w * .47), int(w * .64)) for k in range(3)]
print(round(100 * sum(v) / len(v)))' "$1"; }
for e in cut none; do
    mkdir -p "$work/$e/data/track_light"
    if [ $e = cut ]; then sed -E 's/^tunnel 1460 1463 gradient [0-9]+/tunnel 1460 1463 gradient 0/' "$repo/data/track_light/CY1.txt" > "$work/$e/data/track_light/CY1.txt"
    else grep -v '1460 1463' "$repo/data/track_light/CY1.txt" > "$work/$e/data/track_light/CY1.txt"; fi
    (cd "$work/$e" && off=1 track=CY1 TNFS_START_NODE=1459 time=night entry='--entry 120' frame mouth_$e 'profile=restomod\nlight_engine=2\n' 2)
done
grep -q '^tunnel 1460 1463 gradient 0' "$work/cut/data/track_light/CY1.txt" || { echo "CY1 has no tunnel at 1460 to cut"; exit 1; }
cut=$(mouth_road "$work/mouth_cut.ppm") none=$(mouth_road "$work/mouth_none.ppm")
echo "road before the mouth at night: $cut with a Gradient 0 tunnel, $none without it (x100)"
[ "$cut" -le $((none + 150)) ] || { echo "a band of light before the tunnel's mouth"; exit 1; }
# at dusk a tunnel's road under the headlights is of one tone: the colours are matched as the hour's tint shows them (matched before it, half of TR7's road at 604 was teal patches)
green=$(track=TR7 time=dusk TNFS_START_NODE=604 TNFS_VIEW=2 entry='--entry 120'; export TNFS_START_NODE TNFS_VIEW   # the near chase view
    frame dusk_tone 'profile=restomod\nlight_engine=2\n' 2 >&2
    python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3); w, h = map(int, d[1].split()); px = d[3]
worst = 0
for x0, x1, y0, y1 in (.2, .38, .55, .95), (.62, .84, .45, .68), (.38, .6, .355, .405):   # left of the car, right of it, ahead
    # by cells of 4 x 4, the dither pattern size, as the eye sees them: a green dot among red ones is no patch
    v = [[sum(px[((y + j) * w + x + i) * 3 + k] for j in range(4) for i in range(4)) for k in (0, 1)] for y in range(int(h * y0), int(h * y1) - 3, 4) for x in range(int(w * x0), int(w * x1) - 3, 4)]
    worst = max(worst, round(100 * sum(g > r + 32 for r, g in v) / len(v)))
print(worst)' "$work/dusk_tone.ppm")
echo "TR7 604 at dusk: $green % of the road greener than red, in the worst of three places"
[ "$green" -le 5 ] || { echo "engine 2: green patches on a dusk tunnel's road"; exit 1; }
