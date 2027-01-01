#!/bin/sh
# A tunnel with its own `tunnel_look` takes its light from that line, not from the time's default line: the default is what a tunnel without one takes. City's long tunnel (nodes 1064..1172), by day, from the cockpit
# at node 1100: the road with its lamps' pools, the walls, the ceiling and the glow of the ceiling's lamps. With the tunnel's own 90 %, the default at 70 % or 20 % gives the same picture, with the lamps at 100 and at 0.
# The same for the reach of its pools: the tunnel's own `reach` wins over the default's, and a line without one takes the default's; a `reach` on a line without `lamps` counts too. A tunnel with no line of its own follows the default.
# The same light on the default line and on the tunnel's own gives the same picture, walls of full light too (they go through the tunnel's tables either way).
# usage: tests/tunnel_own_look_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_ownlook.XXXXXX")
shot() {   # name, the default line after `tunnel_look`, the tunnel's own line after `tunnel_look 1064 1172` or "" (the picture $work/NAME.ppm); each shot its own user, pref and mods folders
  mkdir -p "$work/u_$1" "$work/m_$1/track_light"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/u_$1" && printf 'psx_dir=\n' >> "$work/u_$1/port.cfg"
  { printf 'track CY1\ntunnel 1064 1172\n\ntime B\n  tunnel_look %s\n' "$2"; [ -z "$3" ] || printf '  tunnel_look 1064 1172 %s\n' "$3"; } > "$work/m_$1/track_light/CY1.txt"
  TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_VIEW=cockpit TNFS_NO_HUD=1 TNFS_START_NODE=1100 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/p_$1" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/u_$1" --mods "$work/m_$1" --drive CY1 --racers 1 --node 25 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
}
d() { printf '%s ffffff lamps %s reach %s' "$1" "$2" "$3"; }   # a default line
shot own70 "$(d 70 100 1)" 90 & shot own20 "$(d 20 100 1)" 90 & shot own70off "$(d 70 0 1)" 90 & shot own20off "$(d 20 0 1)" 90 &
wait
shot dflt70 "$(d 70 100 1)" "" & shot dflt20 "$(d 20 100 1)" "" & shot reach1 "$(d 70 100 1)" "90 lamps 100 reach 1" & shot reach4 "$(d 70 100 4)" "90 lamps 100 reach 1" &
wait
shot inherit4 "$(d 70 100 4)" "90 lamps 100" &
wait
# a reach without `lamps` counts too: on the tunnel's line, on the default's, and alone on a tunnel's line
shot alone1 "$(d 70 100 4)" "90 reach 1" & shot bare1 "70 ffffff reach 1" "" & shot bare4 "70 ffffff reach 4" "" &
shot dflt4 "$(d 70 100 4)" "" & shot onlyr "$(d 70 100 4)" "reach 1" &
wait
# City 2's first tunnel (592..767) on the shipped rows, whose walls carry full light: 10 % on the default line or on the tunnel's own
cy2() {   # name, the default line after `tunnel_look`, the tunnel's own line or ""
  mkdir -p "$work/u_$1" "$work/m_$1/track_light"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/u_$1" && printf 'psx_dir=\n' >> "$work/u_$1/port.cfg"
  awk -v d="$2" -v o="$3" '$1 == "time" { b = $2 } b == "B" && $1 == "tunnel_look" { next } { print } $1 == "time" && $2 == "B" { print "  tunnel_look " d; if (o != "") print "  tunnel_look 592 767 " o }' data/track_light/CY2.txt > "$work/m_$1/track_light/CY2.txt"
  TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_MIDDAY=1 TNFS_FRAMES=1 TNFS_VIEW=1 TNFS_NO_HUD=1 TNFS_START_NODE=632 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/p_$1" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/u_$1" --mods "$work/m_$1" --drive CY2 --racers 1 --node 4 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
}
cy2 full "$(d 10 100 1)" "" & cy2 fullown "$(d 90 100 1)" 10 &
wait
python3 -I - "$work" << 'PY' || exit 1
import sys
w = sys.argv[1]
def pixels(n):
    try:
        d = open("%s/%s.ppm" % (w, n), "rb").read().split(b"\n", 3)
    except OSError:
        print("FAIL: no picture %s" % n); sys.exit(1)
    return d[3]
def differ(a, b):
    p, q = pixels(a), pixels(b)
    return sum(1 for i in range(0, len(p), 3) if p[i:i + 3] != q[i:i + 3])
ok = True
for a, b, what in (("own70", "own20", "the default line changes a tunnel with its own light (lamps 100)"),
                   ("own70off", "own20off", "the default line changes a tunnel with its own light (lamps 0)"),
                   ("reach1", "reach4", "the default's reach changes a tunnel with its own reach")):
    n = differ(a, b)
    if n:
        print("FAIL: %s: %d pixels" % (what, n)); ok = False
n = differ("full", "fullown")
if n:
    print("FAIL: the same light reads differently on the default line and on the tunnel's own (walls of full light): %d pixels" % n); ok = False
if differ("dflt70", "dflt20") < 50000:
    print("FAIL: a tunnel with no line of its own does not follow the default"); ok = False
if differ("reach1", "inherit4") < 5000:
    print("FAIL: a tunnel's line without a reach does not take the default's"); ok = False
if differ("own70", "own70off") < 5000:
    print("FAIL: no lamps' pools inside the tunnel (lamps 100 and 0 give the same picture)"); ok = False
n = differ("alone1", "reach4")
if n:
    print("FAIL: a tunnel's reach without its own lamps does not count: %d pixels from the same with lamps" % n); ok = False
if differ("bare1", "bare4") < 5000:
    print("FAIL: the default's reach without lamps does not count"); ok = False
if differ("onlyr", "dflt4") < 5000:
    print("FAIL: a tunnel's line with only a reach does not count"); ok = False
sys.exit(0 if ok else 1)
PY
echo "tunnel_own_look_game: ok" && rm -rf "${work:?}"
