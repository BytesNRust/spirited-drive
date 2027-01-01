#!/bin/sh
# The author's own 3D model on a from-scratch track, in the race: a wall added with «Add the model» and set beside the road, Build + Install into a scratch
# player folder, and the game, headless, takes a picture from behind the car just before it: the picture differs from the same track's with no object by much more
# than noise. (The colours are the track's palette, which has no red: the red wall is painted ochre.) Needs the game's files (original/): the test is only registered when it is there.
# usage: editor_model_race.sh EDITOR TNFS ORIGINAL_DIR
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2 original=$3
[ -f "$original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no game files in $original"; exit 77; }
player="$work/player"
mkdir -p "$player" "$work/wall" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$player"
python3 -I - "$work/wall" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
d = sys.argv[1]
rows = b"".join(b"\0" + bytes((255, 0, 0, 255)) * 16 for _ in range(16))
open(d + "/wall.png", "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 16, 16, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
open(d + "/wall.mtl", "w").write("newmtl wall\nmap_Kd wall.png\n")
# 8 m long along the road's side and 6 m high, both faces
open(d + "/wall.obj", "w").write("mtllib wall.mtl\nv -4 0 0\nv 4 0 0\nv 4 6 0\nv -4 6 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl wall\nf 1/1 2/2 3/3 4/4\nf 4/4 3/3 2/2 1/1\n")
PY

# pixels of two PPMs of one size that differ
differ() {
    python3 -I - "$1" "$2" <<'PY'
import sys
a, b = (open(f, "rb").read().split(b"\n", 3)[3] for f in sys.argv[1:])
print(sum(1 for k in range(0, len(a), 3) if a[k:k + 3] != b[k:k + 3]))
PY
}

race() {   # NAME: build, install and photograph the car at node 80
    "$editor" "$work/$1" --user "$player" --frames 2 --build --install --game "$tnfs" >"$work/log" 2>&1 || { fail "Build and Install of $1: $(cat "$work/log")"; return 1; }
    env TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_WEATHER=clear TNFS_START_NODE=80 SDL_RENDER_DRIVER=software \
        "$tnfs" --data "$original" --user "$player" --mods "$player/mods/$1" --drive "$1" --car 5 --racers 1 --node 60 --screenshot "$work/$1.ppm" >"$work/race.log" 2>&1 ||
        { fail "the race on $1 did not run: $(tail -3 "$work/race.log")"; return 1; }
}

for name in bare walled; do
    "$editor" "$work/$name" --user "$work/u" --frames 2 --save >"$work/log" 2>&1 || fail "New project $name: $(cat "$work/log")"
done
(cd "$work" && "$editor" walled --user u --window 1280x800 --frames 150 --steps "ui-click:step_Edges and scenery,layout-settled:30,ui-click:scenery_model,ui-text:wall/wall.obj,patience:5,ui-click:scenery_add_model,patience:5,save") >"$work/log" 2>&1 || fail "Add the model: $(cat "$work/log")"
python3 -I - "$work/walled/trace.json" <<'PY'
import json, sys
p = sys.argv[1]
d = json.load(open(p))
d["scenery"] = [{"node": n, "side_m": s, "picture": 64} for n in (86, 90, 94) for s in (-9, 9)]
d["version"] = max(d.get("version", 1), 7)
json.dump(d, open(p, "w"))
PY
race bare && race walled || exit "$failures"
n=$(differ "$work/bare.ppm" "$work/walled.ppm")
echo "pixels that differ: $n"
[ "$n" -gt 15000 ] || fail "the model is not seen in the race: only $n pixels differ from the track without it"
[ "$failures" = 0 ] && echo "editor_model_race: ok"
exit "$failures"
