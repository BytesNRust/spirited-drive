#!/bin/sh
# Objects beside an own track's road, in the window, headless: the step "Edges and scenery"; a click on the plan places nothing until "Place by clicking" is
# ticked; placed objects are saved, copied, removed, and Build writes them into the piece.
# usage: editor_scenery_window.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
step="ui-click:step_Edges and scenery,layout-settled:30"

objects() { grep -o '"node"' "$work/p/trace.json" | wc -l | tr -d ' '; }

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,plan-click:12,200,save" >"$work/log" 2>&1 || fail "a click, not ticked: $(cat "$work/log")"
[ "$(objects)" = 0 ] || fail "a click placed an object with Place by clicking off: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_place,plan-click:12,200,plan-click:-40,600,save" >"$work/log" 2>&1 || fail "placing: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "two clicks did not place two objects: $(cat "$work/p/trace.json")"

# dragging an object moves it (the one near 12, 200 m is taken and dropped left of the road, further on: it keeps its place from the mouse, so about -31 m), one drag one step to undo
first() { grep -o '"node": [0-9]*, "side_m": [-0-9.]*' "$work/p/trace.json" | head -n 1; }
was=$(first)
"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_place,plan-drag:12,200,-30,400,save" >"$work/log" 2>&1 || fail "the drag: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "a drag placed or removed an object: $(cat "$work/p/trace.json")"
case "$(first)" in *'"side_m": -3'[0-3]'.'*) ;; *) fail "the dragged object is not where it was dropped: $(first), was $was" ;; esac
dropped=$(first)
"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_place,plan-drag:-30,400,12,200,undo,save" >"$work/log" 2>&1 || fail "the drag undone: $(cat "$work/log")"
[ "$(first)" = "$dropped" ] || fail "one undo did not put the dragged object back: $(first), want $dropped"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_copy,save" >"$work/log" 2>&1 || fail "Copy: $(cat "$work/log")"
[ "$(objects)" = 3 ] || fail "Copy did not add the third: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_remove,save,build" >"$work/log" 2>&1 || fail "Remove and Build: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "Remove did not take one: $(cat "$work/p/trace.json")"
grep -q '^build: built ' "$work/log" || fail "Build of a track with objects: $(cat "$work/log")"

# what was chosen last wins: a road point chosen after the object (the plan, the list, select all) is what the key takes, and so is a point chosen on a project
# just opened, where no object was ever chosen
npoints() { python3 -I -c 'import json, sys; print(len(json.load(open(sys.argv[1]))["points"]))' "$work/p/trace.json"; }
cp "$work/p/trace.json" "$work/two-objects.json"
for pick in "ui-click:scenery_row0,click:2" "ui-click:scenery_row0,row:2" "click:2"; do
    cp "$work/two-objects.json" "$work/p/trace.json"
    n=$(npoints)
    "$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,$pick,key:Delete,save" >"$work/log" 2>&1 || fail "$pick: $(cat "$work/log")"
    [ "$(objects)" = 2 ] || fail "$pick then Delete took an object, not the point: $(cat "$work/p/trace.json")"
    [ "$(npoints)" = $((n - 1)) ] || fail "$pick then Delete did not take the point: $(cat "$work/p/trace.json")"
done
cp "$work/two-objects.json" "$work/p/trace.json"
"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,select-all,key:Delete,save" >"$work/log" 2>&1 || fail "Select all: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "Select all then Delete took an object: $(cat "$work/p/trace.json")"
cp "$work/two-objects.json" "$work/p/trace.json"

# the Delete key with an object chosen takes the object, not a point of the road (X does what Delete does)
points() { sed -n '/"points"/,/]/p' "$work/p/trace.json" | cksum; }
before=$(points)
for key in Delete X; do
    n=$(objects)
    "$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,click:2,ui-click:scenery_row0,key:$key,save" >"$work/log" 2>&1 || fail "key $key: $(cat "$work/log")"
    [ "$(objects)" = $((n - 1)) ] || fail "key $key did not take the chosen object: $(cat "$work/p/trace.json")"
    [ "$(points)" = "$before" ] || fail "key $key with an object chosen changed the road's points: $(cat "$work/p/trace.json")"
done

# an object on a road point is drawn over the point's square: the only object is chosen, so its dot (viewport.cpp SELECTED, no point selected) is in the picture
python3 - "$work/p/trace.json" <<'PY'
import json, sys
t = json.load(open(sys.argv[1]))
t["version"] = 7   # the objects' list is read from version 7
t["scenery"] = [{"node": 0, "side_m": 0, "height_m": 0, "turn_deg": 0, "picture": 0}]
json.dump(t, open(sys.argv[1], "w"))
PY
"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0" --shot "$work/on.png" >"$work/log" 2>&1 || fail "the picture: $(cat "$work/log")"
python3 -I - "$(dirname "$0")/../tools" "$work/on.png" <<'PY' || fail "the object on a road point is hidden under the point's square"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2]).convert("RGB")
dot = bytes((255, 220, 0))
n = sum(1 for row in pic._rows for x in range(0, len(row), 3) if row[x:x + 3] == dot)
print("pixels of the object's dot:", n)
sys.exit(0 if n >= 20 else 1)
PY
# the list and the chosen object's Picture box show the picture itself: each place has something drawn in it, and another picture draws something else there
for pic in 0 4; do
    python3 -I -c 'import json, sys; t = json.load(open(sys.argv[1])); t["scenery"][0]["picture"] = int(sys.argv[2]); json.dump(t, open(sys.argv[1], "w"))' "$work/p/trace.json" "$pic"
    "$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,layout-settled:30,ui-rect:scenery_list_picture,ui-rect:scenery_chosen_picture" --shot "$work/pic$pic.png" >"$work/pic$pic.log" 2>&1 || fail "picture $pic: $(cat "$work/pic$pic.log")"
done
python3 -I - "$(dirname "$0")/../tools" "$work" <<'PY' || fail "the object's picture is not shown in the list and in the Picture box"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image

def crop(pic, name):
    log = open(f"{sys.argv[2]}/pic{pic}.log").read()
    line = next(l for l in log.splitlines() if l.startswith(f"ui rect: {name} "))
    x, y, w, h = map(int, line.split()[3:7])
    rows = Image.open(f"{sys.argv[2]}/pic{pic}.png").convert("RGB")._rows
    return [bytes(row[x * 3:(x + w) * 3]) for row in rows[y:y + h]]

bad = 0
for name in ("scenery_list_picture", "scenery_chosen_picture"):
    a, b = crop(0, name), crop(4, name)
    for c in (a, b):
        if len({r[i:i + 3] for r in c for i in range(0, len(r), 3)}) < 2:
            print(name, "is empty")
            bad = 1
    if a == b:
        print(name, "is the same for two pictures")
        bad = 1
sys.exit(bad)
PY
# the track's own 3D model: its file typed in the field, «Add the model», then placed like a picture and built
mkdir -p "$work/wall"
python3 -I - "$work/wall" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
d = sys.argv[1]
rows = b"".join(b"\0" + bytes((200, 40, 40, 255)) * 16 for _ in range(16))
open(d + "/wall.png", "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 16, 16, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
open(d + "/wall.mtl", "w").write("newmtl wall\nmap_Kd wall.png\n")
open(d + "/wall.obj", "w").write("mtllib wall.mtl\nv -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl wall\nf 1/1 2/2 3/3 4/4\n")
PY
# the path is typed relative to the folder the editor runs in: a step takes a short text
(cd "$work" && "$editor" p --user u --window 1280x800 --frames 150 --steps "$step,ui-click:scenery_model,ui-text:wall/wall.obj,patience:5,ui-click:scenery_add_model,patience:5,ui-click:scenery_place,plan-click:12,200,save,build" --shot model.png) >"$work/log" 2>&1 || fail "Add the model: $(cat "$work/log")"
[ -f "$work/p/stage1/objects/00.pair" ] || fail "the model is not kept in the project: $(cat "$work/log")"
grep -q '"picture": 64' "$work/p/trace.json" || fail "the model was not placed: $(cat "$work/p/trace.json")"
grep -q '^build: built ' "$work/log" || fail "Build of a track with a model: $(cat "$work/log")"
# a second one added and taken out again with its button: project.ini says so; Undo brings it back
add="$step,ui-click:scenery_model,ui-text:wall/wall.obj,patience:5,ui-click:scenery_add_model,patience:5,ui-click:scenery_remove_model,patience:5"
(cd "$work" && "$editor" p --user u --window 1280x800 --frames 150 --steps "$add,save" --shot taken.png) >"$work/log" 2>&1 || fail "Take out: $(cat "$work/log")"
grep -q '^models_removed=2$' "$work/p/project.ini" || fail "the model was not taken out: $(cat "$work/p/project.ini" "$work/log")"
(cd "$work" && "$editor" p --user u --window 1280x800 --frames 150 --steps "$add,undo,patience:5,save" --shot back.png) >"$work/log" 2>&1 || fail "Undo of Take out: $(cat "$work/log")"
[ -f "$work/p/stage1/objects/02.pair" ] && grep -q '^models_removed=2$' "$work/p/project.ini" || fail "Undo did not bring the model back: $(cat "$work/p/project.ini" "$work/log")"

exit "$failures"
