#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/png_diff.py (the pixel count of two pictures: ImageMagick's `compare -metric AE`, python standard library only) and tools/menu_compare.sh
# with it: a made-up menu_walk.sh gives each binary its own pictures, and every target says the same / differs N px / expected / two sizes.
# No game, no ImageMagick. usage: menu_compare_python.sh REPO
set -u
repo=${1:?usage: menu_compare_python.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }

py=$work/mk.py
cat > "$py" <<'PY'
import sys
sys.path.insert(0, sys.argv[1] + "/tools")
from rgb_image import _Picture
# mk.py REPO OUT W H [x,y,r,g,b ...]: a grey picture with some pixels set
w, h = int(sys.argv[3]), int(sys.argv[4])
rows = [bytearray([40, 50, 60] * w) for _ in range(h)]
for a in sys.argv[5:]:
    x, y, r, g, b = map(int, a.split(","))
    rows[y][x * 3:x * 3 + 3] = bytes([r, g, b])
_Picture(w, h, [bytes(r) for r in rows]).save_png(sys.argv[2])
PY
mk() { python3 "$py" "$repo" "$@"; }
pd() { python3 "$repo/tools/png_diff.py" "$1" "$2" "$work/d.png" 2>&1 >/dev/null; }

mk "$work/a.png" 20 10
mk "$work/same.png" 20 10
mk "$work/three.png" 20 10 1,1,41,50,60 5,5,40,50,61 19,9,0,0,0
mk "$work/big.png" 21 10
[ "$(pd "$work/a.png" "$work/same.png")" = 0 ] || fail "two equal pictures are not 0"
[ "$(pd "$work/a.png" "$work/three.png")" = 3 ] || fail "three pixels, one channel off by one each, are not 3"
pd "$work/a.png" "$work/big.png" | grep -Eq '^[0-9]' && fail "pictures of two sizes gave a number"
pd "$work/a.png" "$work/nothing.png" | grep -Eq '^[0-9]' && fail "a missing picture gave a number"
python3 "$repo/tools/png_diff.py" "$work/a.png" "$work/three.png" "$work/d.png" 2>/dev/null; [ $? = 1 ] || fail "exit status of a difference is not 1"
python3 "$repo/tools/png_diff.py" "$work/a.png" "$work/same.png" "$work/d.png" 2>/dev/null; [ $? = 0 ] || fail "exit status of equal pictures is not 0"
python3 "$repo/tools/png_diff.py" "$work/a.png" "$work/three.png" "$work/d.png" 2>/dev/null
python3 -c "
import sys; sys.path.insert(0, '$repo/tools')
from rgb_image import Image
d = Image.open('$work/d.png')
assert d.size == (20, 10) and d.getpixel((1, 1)) == (255, 0, 0) and d.getpixel((0, 0)) != (255, 0, 0)" || fail "the difference picture does not show the pixels in red"

# menu_compare.sh in a copy of tools/ with a made-up menu_walk.sh: binary A's pictures are $work/a.png, binary B's are by target
t=$work/tools
mkdir -p "$t"
cp "$repo/tools/menu_compare.sh" "$repo/tools/png_diff.py" "$repo/tools/rgb_image.py" "$t/"
cat > "$t/menu_walk.sh" <<'SH'
# menu_walk.sh BIN OUTDIR TARGET: the bin is a script that names the picture
cp "$($1)" "$2/$3.png"
SH
for n in A B; do mkdir -p "$work/bin$n"; done
printf '%s\n' "echo $work/a.png" > "$work/binA/tnfs"
cat > "$work/binB/tnfs" <<SH
case \$0 in *) ;; esac
echo "$work/\$(cat $work/which)"
SH
chmod +x "$work/binA/tnfs" "$work/binB/tnfs"
printf '%s\n' same.png > "$work/which"
out=$(TARGETS="options controls" cd "$t" && TARGETS="options controls" sh "$t/menu_compare.sh" "$work/binA/tnfs" "$work/binB/tnfs" "$work/o1" 2>&1); rc=$?
[ "$rc" = 0 ] || fail "equal pictures: exit $rc, not 0 ($out)"
case $out in *"menu_compare: 2 same, 0 differ, 0 failed, of 2"*) ;; *) fail "equal pictures: wrong summary ($out)" ;; esac
printf '%s\n' three.png > "$work/which"
out=$(TARGETS="options controls" sh "$t/menu_compare.sh" "$work/binA/tnfs" "$work/binB/tnfs" "$work/o2" 2>&1); rc=$?
[ "$rc" = 1 ] || fail "three pixels differ: exit $rc, not 1 ($out)"
case $out in *"options: differs 3 px (diff:"*"menu_compare: 0 same, 2 differ, 0 failed, of 2"*) ;; *) fail "three pixels differ: wrong lines ($out)" ;; esac
out=$(TARGETS="options controls" EXPECTED=controls sh "$t/menu_compare.sh" "$work/binA/tnfs" "$work/binB/tnfs" "$work/o3" 2>&1); rc=$?
case $out in *"controls: differs 3 px (expected)"*"1 differ, 0 failed, 1 expected"*) ;; *) fail "expected target: wrong lines ($out)" ;; esac
printf '%s\n' big.png > "$work/which"
out=$(TARGETS="options" sh "$t/menu_compare.sh" "$work/binA/tnfs" "$work/binB/tnfs" "$work/o4" 2>&1); rc=$?
case $out in *"options: differs, no pixel count"*) ;; *) fail "two sizes: wrong line ($out)" ;; esac
[ "$rc" = 1 ] || fail "two sizes: exit $rc, not 1"

[ "$failures" -eq 0 ] && echo "menu_compare_python: ok"
exit "$failures"
