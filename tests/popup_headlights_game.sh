#!/bin/sh
# Pop-up headlights in a race: a car imported with a "popup" object raises its lids when its headlights are on. The box car with a lid added:
# at night in Restomod the game says the lids of slot 0 are up; by day on the same road it never does.
# usage: tests/popup_headlights_game.sh TNFS STUDIO FIXTURE_DIR ORIGINAL_DIR DATA_DIR [EDITOR]
set -u
tnfs=$1
studio=$2
fixture=$3
orig=$4
port=$5
editor=${6:-}
[ -f "$orig/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0

"$studio" car new --template viper --id box-car --stem BOXCAR --out "$work/piece" --data "$orig" --port-data "$port" >"$work/log" 2>&1 ||
    fail "car new: $(cat "$work/log")"
cp "$fixture"/box.mtl "$fixture"/box.obj "$fixture"/box_*.png "$work/"
cat >>"$work/box.obj" <<'OBJ'
o popup
usemtl paint
v 40 85 180
v 80 85 180
v 80 100 230
v 40 100 230
vt 0 0
vt 1 0
vt 1 1
vt 0 1
f -4/-4 -3/-3 -2/-2 -1/-1
OBJ
"$studio" car import "$work/piece" --obj "$work/box.obj" --data "$orig" >"$work/log" 2>&1 || fail "car import with a popup: $(cat "$work/log")"
# the paint's texels marked as the lid's lamps (grey 176, a mask of any size): what the NFS III importer writes on the lid's lights
mkdir -p "$work/piece/car_masks/BOXCAR"
python3 -I - "$work/piece/car_masks/BOXCAR/pain_mask.png" <<'PY'
import struct, sys, zlib
def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
rows = b"".join(b"\0" + b"\xb0" * 8 for _ in range(8))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 8, 8, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
PY

race() {   # light time
    rm -rf "$work/user"
    mkdir -p "$work/user"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'light_effects=1\n' >> "$work/user/port.cfg"
    printf 'light_effects=1\nextra_liveries=0\n' >>"$work/user/restomod.cfg"
    TNFS_LIGHT_TIME=$1 TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=90 timeout -k 5 120 "$tnfs" --data "$orig" --user "$work/user" --mods "$work/piece" \
        --drive TR1 --car box-car --racers 1 --node 200 --screenshot "$work/shot.ppm" >/dev/null 2>"$work/err" ||
        fail "the race by $1: $(tail -3 "$work/err")"
}
race night
grep -q "popup: slot 0 up" "$work/user/logs/spirited-drive.log" || fail "at night the lids did not come up: $(grep -E "popup|lamps: |car_lamps" "$work/user/logs/spirited-drive.log" | head -5)"
race day
grep -q "popup: slot 0 up" "$work/user/logs/spirited-drive.log" && fail "by day the lids came up"

# Studio's Preview: "Headlights up" raises the same lid
if [ -n "$editor" ]; then
    preview() {   # lights shot
        timeout -k 5 120 "$editor" "$work/piece" --view night --lights "$1" --frames 14 --model-shot "$2" --user "$work/studio-$1" --cd "$orig" --port-data "$port" >"$work/log" 2>&1 ||
            fail "Preview with --lights $1: $(tail -3 "$work/log")"
    }
    preview head "$work/down.png"
    preview head,up "$work/up.png"
    grep -q -- "--lights head,up" "$work/log" && fail "--lights up is not a word Studio knows: $(cat "$work/log")"
    python3 -I "$(dirname "$0")/../tools/png_diff.py" "$work/down.png" "$work/up.png" "$work/diff.png" >/dev/null 2>&1 && fail "Headlights up changed nothing in the Preview"
fi

[ "$failures" -eq 0 ] && echo "popup_headlights_game: ok"
exit $((failures > 0))
