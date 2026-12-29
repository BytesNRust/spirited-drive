#!/bin/sh
# The Model window's controls clicked as a person does (ui_probe names the widgets, the steps ui-click send the mouse): Enlarge floats it and Dock back puts it where it was, the camera kept; the Look selector
# (soft edges and Shine are Restomod's), the Shine and Render scale combos; the Card row, only in the Card view. Needs the player's game files (original/): skipped (exit 77) without them.
# usage: editor_model_flow.sh EDITOR REPO [PART]
# PART a..d runs one quarter of the flows, all runs the four: ctest runs a..d side by side (the whole took six minutes alone in a sanitizer build). Each part has its own scratch folder and makes its own kit.
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
part=${3:-all}
case $part in all|a|b|c|d) ;; *) echo "FAIL: no part '$part'" >&2; exit 1;; esac
runs() { [ "$part" = all ] || [ "$part" = "$1" ]; }
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
kit="$ws/cars/car-supra"   # made by the first run (part a's first flow; the other parts make it with a run of their own), opened by the others
# --frames 4 after the new car: a run lasts as long as its steps; frames past them drew the car again for nothing, 10 to 25 s a run on an old Mac. The runs that make the new car too: they end once its Convert PSD has (psd-settle; the run fails if it has not)
run() { u=$1; shift; "$editor" --workspace "$ws" --user "$work/$u" --cd "${CD:-$repo/original}" --port-data "$repo/data" --window 1280x800 "$@"; }
state() { echo "$out" | grep '^model: ' | sed -n "$1p"; }
high() { echo "$1" | sed -n 's/^model picture: [0-9]* x \([0-9]*\), [1-9][0-9]* drawn.*/\1/p' | tail -1; }   # the picture's height: 480 times the scale, less in a wide panel (the picture has no more pixels than the game's frame at the scale)

if [ "$part" != all ] && [ "$part" != a ]; then
    out=$(run u0 --frames 4 --steps new-car:0,psd-settle:600 2>&1) || fail "new car: $out"
    echo "$out" | grep -q "^psd: settled" || fail "the new car's Convert PSD did not end: $out"
fi

if runs a; then
# Enlarge then Dock back: floating, then docked again, the camera the same
out=$(run u1 --frames 4 --steps new-car:0,psd-settle:600,camera:0,camera:3,ui-click:model_enlarge,psd-wait:3,camera:3,ui-click:model_enlarge,psd-wait:3,camera:3,camera:0 2>&1) || fail "enlarge flow: $out"
echo "$out" | grep -q 'no such widget' && fail "the Enlarge button was not on screen: $out"
echo "$out" | grep -q "^psd: settled" || fail "the new car's Convert PSD did not end: $out"
[ "$(state 1 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "the Model window did not start docked: $(state 1)"
[ "$(state 2 | cut -d' ' -f2-5)" = "big 1 docked 0" ] || fail "Enlarge did not float it: $(state 2)"
[ "$(state 3 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "Dock back did not put it back in the dock: $(state 3)"
cams=$(echo "$out" | grep '^camera: ')
[ "$(echo "$cams" | sed -n 1p)" = "$(echo "$cams" | sed -n 2p)" ] || fail "the camera changed through Enlarge and Dock back: $cams"

# the Look selector is on screen and starts on Restomod (soft edges on, Shine at Full); Stock turns both off and shades Shine (a click on it opens nothing); back to Restomod gives Shine back as it was. The Render scale combo is on screen
look() { echo "$1" | awk '{print $(NF-2), $NF}'; }   # soft edges' and shine's fields are at the end of the state line: "look L shine S"
out=$(run u2 --frames 4 "$kit" --steps psd-wait:3,camera:3,ui-click:model_look,psd-wait:3,ui-click:look_stock,psd-wait:3,camera:3,ui-click:model_shine,psd-wait:3,ui-absent:shine_full,ui-click:model_look,psd-wait:3,ui-click:look_restomod,psd-wait:3,camera:3 2>&1) || fail "look flow: $out"
echo "$out" | grep -q 'no such widget' && fail "a look widget was not on screen: $out"
[ "$(state 1 | cut -d' ' -f6-9)" = "scale 2 soft 1" ] || fail "the Model did not start at the player's render scale 2 with soft edges on: $(state 1)"
[ "$(state 1 | sed 's/.* look /look /')" = "look 2 shine 2" ] || fail "the Model did not start as Restomod with Shine Full: $(state 1)"
[ "$(state 2 | cut -d' ' -f8-9)" = "soft 0" ] || fail "Stock did not turn the soft edges off: $(state 2)"
[ "$(state 2 | sed 's/.* look /look /')" = "look 0 shine 0" ] || fail "Stock did not put Shine at Off: $(state 2)"
[ "$(state 3 | sed 's/.* look /look /')" = "look 2 shine 2" ] || fail "Restomod did not give Shine back: $(state 3)"
out=$(run u2 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_shine,psd-wait:3,ui-click:shine_soft,psd-wait:3,camera:3 2>&1) || fail "shine combo: $out"
[ "$(state 1 | sed 's/.* look /look /')" = "look 2 shine 1" ] || fail "Shine Soft was not taken: $(state 1)"
out=$(run u2 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_render_scale,psd-wait:3 2>&1) || fail "render scale combo: $out"
echo "$out" | grep -q 'no such widget' && fail "the Render scale combo was not on screen: $out"

# In race: the Model's picture in a race's colours, the Model's again with Model; no Card row
out=$(run u2b --orbit 215,18,470 --paint 1 --frames 4 "$kit" --steps psd-wait:3 --model-shot "$work/view_model.png" 2>&1) || fail "model view shot: $out"
out=$(run u2b --orbit 215,18,470 --paint 1 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_view_race,psd-wait:3,ui-absent:model_palette,ui-absent:card_backdrop --model-shot "$work/view_race.png" 2>&1) || fail "In race view: $out"
echo "$out" | grep -q 'no such widget' && fail "the In race choice was not on screen: $out"
echo "$out" | grep -q '^model picture: [0-9]* x [0-9]*, [1-9][0-9]* drawn' || fail "In race has no car in it: $out"
cmp -s "$work/view_model.png" "$work/view_race.png" && fail "In race draws the Model's own colours"
out=$(run u2b --orbit 215,18,470 --paint 1 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_view_race,psd-wait:3,ui-click:model_view_model,psd-wait:3 --model-shot "$work/view_back.png" 2>&1) || fail "back to Model: $out"
cmp -s "$work/view_model.png" "$work/view_back.png" || fail "back on Model the colours are not the Model's own"

# the Card row is the Card view's alone, with the menu's palette as a control of it
out=$(run u3 --frames 4 "$kit" --steps psd-wait:3,ui-absent:model_palette,ui-absent:card_backdrop,card-view:1,0,psd-wait:3,ui-click:model_palette,psd-wait:3,ui-click:palette_menu,psd-wait:3 2>&1) || fail "card row: $out"
echo "$out" | grep -q 'no such widget' && fail "a card control was not on screen in the Card view: $out"
out=$(run u3 --render-scale 1 --frames 4 "$kit" --steps psd-wait:3,camera:3 2>&1) || fail "scale 1: $out"
[ "$(state 1 | cut -d' ' -f6-9)" = "scale 1 soft 1" ] || fail "--render-scale 1 did not set the scale: $(state 1)"

# the player's own render scale: restomod.cfg's
mkdir -p "$work/u4"
printf 'render_scale=3\n' > "$work/u4/restomod.cfg"
out=$(run u4 --frames 4 "$kit" --steps psd-wait:3,camera:3 2>&1) || fail "player scale: $out"
[ "$(state 1 | cut -d' ' -f6-7)" = "scale 3" ] || fail "the Model did not start at the player's render_scale 3: $(state 1)"

fi

if runs b; then
# the picture is as high as the game's frame at the render scale (480 times it) and as wide as the panel's shape says (read from the buffer, not the screen's copy: the software renderer cannot show it), and the soft edges are in it
# from scale 2 and not at 1
# the distance is given: a user's first run fits the car while the layout settles, so two pictures would differ by that alone
for sc in 1 2; do
    for sw in on off; do
        out=$(run u5 --render-scale $sc --soft $sw --shine on --orbit 215,18,470 --paint 1 --frames 4 "$kit" --steps psd-wait:3 --model-shot "$work/pic_${sc}_$sw.png" 2>&1) || fail "model shot scale $sc soft $sw: $out"
    done
done
[ "$(high "$out")" -gt 480 ] 2>/dev/null || fail "the scale 2 picture is not higher than the scale 1 frame's 480, with a car in it: $out"
out1=$(run u5 --render-scale 1 --soft on --shine on --orbit 215,18,470 --paint 1 --frames 4 "$kit" --steps psd-wait:3 --model-shot "$work/pic_1_on2.png" 2>&1)
echo "$out1" | grep -q '^model picture: [0-9]* x [0-9]*, [1-9][0-9]* drawn$' || fail "the scale 1 picture has no car in it: $out1"
[ "$(high "$out1")" -lt "$(high "$out")" ] 2>/dev/null || fail "the scale 1 picture is not smaller than the scale 2 one: $(high "$out1") and $(high "$out")"
cmp -s "$work/pic_1_on.png" "$work/pic_1_off.png" || fail "at render scale 1 the soft edges changed the picture"
cmp -s "$work/pic_2_on.png" "$work/pic_2_off.png" && fail "at render scale 2 the soft edges did not change the picture"

fi

if runs c; then
# a layout saved with the Model floating (Enlarge, then the window closed): Dock back has no node it came from, and docks beside the other panels; Enlarge and Dock back work again after it
run u6 --frames 4 "$kit" --big --steps psd-wait:3 >/dev/null 2>&1 || fail "the floating layout was not made"
awk '/^\[Window\]\[Model\]/ { m = 1; next } /^\[/ { m = 0 } m && /^DockId=/ { found = 1 } END { exit found }' "$work/u6/track-editor.ini" || fail "the saved layout has the Model docked: the floating case is not tested"
out=$(run u6 --frames 4 "$kit" --steps psd-wait:3,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3 2>&1) || fail "floating layout: $out"
[ "$(state 1 | cut -d' ' -f2-5)" = "big 0 docked 0" ] || fail "the saved layout did not start the Model floating: $(state 1)"
[ "$(state 2 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "Dock back did nothing with the Model floating from a saved layout: $(state 2)"
[ "$(state 3 | cut -d' ' -f2-5)" = "big 1 docked 0" ] || fail "Enlarge after it did not float the window: $(state 3)"
[ "$(state 4 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "Dock back after Enlarge did not dock it: $(state 4)"

# Reset layout with the window enlarged: it is docked again, not enlarged, and Enlarge works from there
out=$(run u7 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_enlarge,psd-wait:4,camera:3,reset-layout,psd-wait:25,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3 2>&1) || fail "reset layout: $out"
[ "$(state 1 | cut -d' ' -f2-5)" = "big 1 docked 0" ] || fail "Enlarge did not float it before the reset: $(state 1)"
[ "$(state 2 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "Reset layout left the Model enlarged or floating: $(state 2)"
[ "$(state 3 | cut -d' ' -f2-5)" = "big 1 docked 0" ] || fail "Enlarge did not work after Reset layout: $(state 3)"

# the soft edges and render scale are the process's (the Preview, the card photos and the captures read them): the Model's own choices (scale 1, soft edges off, a hand moving the camera) leave them as they were
out=$(run u8 --render-scale 1 --soft off --frames 4 "$kit" --steps psd-wait:3,camera:1,psd-wait:3,camera:3 2>&1) || fail "studio state: $out"
[ "$(state 1 | cut -d" " -f6-14)" = "scale 1 soft 0 studio scale 2 soft 1" ] || fail "the Model's own scale or Soft edges reached the rest of the Studio: $(state 1)"

# nor does a card photo, which is drawn with the Model's choices
out=$(run u8b --render-scale 1 --soft off --frames 4 "$kit" --steps psd-wait:3,card-view:1,0,psd-wait:3,card-photo,status,camera:3 2>&1) || fail "studio state after a card photo: $out"
echo "$out" | grep -q '^status: card.png made' || fail "no card photo was made: $out"
[ "$(state 1 | cut -d" " -f6-14)" = "scale 1 soft 0 studio scale 2 soft 1" ] || fail "a card photo left the Model's scale or Soft edges on the rest of the Studio: $(state 1)"

# what moves is drawn on the scale 1 frame (Auto-rotate here), and the full frame when it stops
out=$(run u9 --render-scale 2 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_auto_rotate,psd-wait:6 --model-shot "$work/rot_on.png" 2>&1) || fail "auto-rotate shot: $out"
rot_on=$(high "$out")
[ -n "$rot_on" ] || fail "with Auto-rotate on there is no picture: $out"
out=$(run u9 --render-scale 2 --frames 4 "$kit" --steps psd-wait:3,ui-click:model_auto_rotate,psd-wait:6,ui-click:model_auto_rotate,psd-wait:6 --model-shot "$work/rot_off.png" 2>&1) || fail "auto-rotate off shot: $out"
[ "$(high "$out")" -gt "${rot_on:-0}" ] 2>/dev/null || fail "with Auto-rotate off again the picture is not the full one (higher than the moving one's $rot_on): $out"

fi

if runs d; then
# the car whole inside the drawing frame from a side (Side is wider than the first view: the framing is made again for it): no row or column at the frame's edge has a car pixel, at render scale 1, 2 and 3
cat > "$work/whole.py" <<'PY'
import struct, sys, zlib
d = open(sys.argv[1], "rb").read()
w, h, depth, ctype = struct.unpack(">IIBB", d[16:26])
assert depth == 8 and ctype == 6, (depth, ctype)
i, idat = 8, b""
while i < len(d):
    n, t = struct.unpack(">I4s", d[i:i + 8])
    if t == b"IDAT": idat += d[i + 8:i + 8 + n]
    i += 12 + n
raw, stride, prev, p = zlib.decompress(idat), w * 4, bytearray(w * 4), 0
xs, ys = [], []
for y in range(h):
    f, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
    p += 1 + stride
    for x in range(stride) if f else ():   # filter 0 (the model shot's writer): nothing to undo
        a = line[x - 4] if x >= 4 else 0; b = prev[x]; c = prev[x - 4] if x >= 4 else 0
        if f == 1: line[x] = (line[x] + a) & 255
        elif f == 2: line[x] = (line[x] + b) & 255
        elif f == 3: line[x] = (line[x] + (a + b) // 2) & 255
        elif f == 4:
            pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
            line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
    prev = line
    cols = [x for x in range(w) if line[4 * x + 3] != 0]
    if cols: ys.append(y); xs += [cols[0], cols[-1]]
if not xs: sys.exit("no car in the picture")
print("car box %d..%d x %d..%d in %d x %d" % (min(xs), max(xs), ys[0], ys[-1], w, h))
sys.exit(0 if min(xs) > 0 and max(xs) < w - 1 and ys[0] > 0 and ys[-1] < h - 1 else 1)
PY
for sc in 1 2 3; do
    out=$(run u11 --render-scale $sc --shine on --frames 4 "$kit" --steps psd-wait:3,ui-click:model_side,psd-wait:4 --model-shot "$work/side_$sc.png" 2>&1) || fail "side view at scale $sc: $out"
    echo "$out" | grep -q 'no such widget' && fail "the Side button was not on screen: $out"
    python3 -I "$work/whole.py" "$work/side_$sc.png" || fail "the car is cut by the frame's edge in the Side view at render scale $sc"
done
# an ini from an older Studio (before the dock was kept per car kind: its windows are floating, there are no dock nodes at all): the layout is built, the Model is docked and Enlarge / Dock back work
mkdir -p "$work/u10"
printf '[Window][Model]\nPos=40,40\nSize=1100,700\nCollapsed=0\n\n[Window][Car]\nPos=60,60\nSize=500,500\nCollapsed=0\n' > "$work/u10/track-editor.ini"
out=$(run u10 --frames 4 "$kit" --steps psd-wait:3,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3,ui-click:model_enlarge,psd-wait:4,camera:3 2>&1) || fail "old ini: $out"
[ "$(state 1 | cut -d' ' -f2-9)" = "big 0 docked 1 scale 2 soft 1" ] || fail "an older ini did not give the Model its dock and the player's scale and soft edges: $(state 1)"
[ "$(state 2 | cut -d' ' -f2-5)" = "big 1 docked 0" ] || fail "Enlarge did not work with an older ini: $(state 2)"
[ "$(state 3 | cut -d' ' -f2-5)" = "big 0 docked 1" ] || fail "Dock back did not work with an older ini: $(state 3)"

# a colour changed in the Color box again and again (a drag does it every frame): the Model makes the scene again for it, at most 10 a second (model_view's rule, checked by test_editor_model_view), and it is
# made again for the last one (the step camera:4 counts the scenes; a headless frame is slower than the 100 ms, so here every change may take one: never more than the changes)
# (psd-wait:N with no Convert PSD running is N frames: 6 after the last change are 6 times the 100 ms at least; 30 took 5 s more for nothing)
mkdir -p "$work/u12"
run u12 --frames 4 "$kit" --steps psd-wait:3,ui-click:add_color,psd-wait:3,save >/dev/null 2>&1 || fail "a color was not added to the kit"
steps=psd-wait:6,camera:4; for n in 1 2 3 4 5 6; do steps="$steps,paint-rgb:0,$((n * 30)),50,90,psd-wait:1"; done
out=$(run u12 --render-scale 2 --paint 1 --frames 4 "$kit" --steps "$steps,psd-wait:6,camera:4,paint-print" 2>&1) || fail "colour changes: $out"
first=$(echo "$out" | grep '^model rebuilds: ' | sed -n 1p | cut -d' ' -f3); last=$(echo "$out" | grep '^model rebuilds: ' | sed -n 2p | cut -d' ' -f3)
[ -n "$last" ] && [ $((last - first)) -ge 1 ] && [ $((last - first)) -le 6 ] || fail "the Model did not make the scene again for 6 colours in 1..6 times: $first -> $last"
# colour 0 is the donor's first (the new car brings its colours; the added one is at the end of the list)
echo "$out" | grep -q '^paints: [^#]*#b4325a ' || fail "the last colour was not the card's: $(echo "$out" | grep '^paints:')"
fi

[ "$failures" = 0 ] || exit 1
