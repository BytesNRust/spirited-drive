#!/bin/sh
# The car page's dash view shortcuts (the game's files needed): day or night, rain, the window's shape, and one button that starts the game in the dash view with them. The last choice
# comes back, and a car of the workspace is built again first, so what was just changed is what is driven. The game is a stand-in that hands the installer to the real one and, for the
# drive, only writes down its command line, environment and the player folder's settings.
# usage: editor_dash_drive.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/P911.CFM" ] && [ -d "$data/car_masks/P911" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
studio() { runs=$((runs + 1)); "$editor" "$@" --user "$work/player$runs" >"$work/log" 2>&1; }

studio --export-car P911 --into "$work/cars" --cd "$orig" --port-data "$data" --frames 1 || fail "Export original car: $(cat "$work/log")"
cp -R "$work/cars/p911" "$work/kit" || fail "no copy of the export"
rm -rf "${work:?}/kit/build"
sed 's/^stem=.*/stem=DASH911/; s/^id=.*/id=dash911/' "$work/kit/mod.ini" > "$work/mod.ini.new" && mv "$work/mod.ini.new" "$work/kit/mod.ini"
python3 -c 'import sys,zlib,struct
w,h=309,166
def ch(t,d): return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d))
raw=b"".join(b"\0"+b"\x80"*(w*3) for _ in range(h))
open(sys.argv[1],"wb").write(b"\x89PNG\r\n\x1a\n"+ch(b"IHDR",struct.pack(">IIBBBBB",w,h,8,2,0,0,0))+ch(b"IDAT",zlib.compress(raw))+ch(b"IEND",b""))' "$work/kit/card.png"

cat > "$work/standin" <<SH
#!/bin/sh
for a in "\$@"; do [ "\$a" = --install ] && exec "$tnfs" "\$@"; done
u=; prev=
for a in "\$@"; do [ "\$prev" = --user ] && u=\$a; prev=\$a; done
printf '%s\n' "\$@" > "$work/game.args"
env > "$work/game.env"
cat "\$u/restomod.cfg" > "$work/game.cfg"
SH
chmod +x "$work/standin"

has() { grep -qx "$2" "$work/game.$1" || fail "$3: no $2 in the game's $1: $(grep -i 'TNFS_\|light\|^--' "$work/game.$1")"; }
drive() {   # PROJECT STEPS
    rm -f "$work/game.args" "$work/game.env" "$work/game.cfg"
    studio "$1" --game "$work/standin" --cd "$orig" --port-data "$data" --frames 4 --steps "$2,drive-wait:60000" || fail "dash drive $2: $(tail -15 "$work/log")"
    [ -f "$work/game.args" ] || { fail "the game was not started by $2: $(tail -15 "$work/log")"; return 1; }
}

# a car of the workspace: night and rain together, 16:10
drive "$work/kit" "patience:10,ui-click:dash_options,patience:2,ui-click:dash_night,ui-click:dash_rain,ui-click:dash_screen_16_10,ui-click:dash_go" && {
    has args dash911 "the car driven"
    has env TNFS_VIEW=0 "the dash view"
    has env TNFS_SCREEN=16:10 "the window"
    has env TNFS_WEATHER=rain "rain"
    has env TNFS_WIPERS=1 "the wipers"
    has cfg light_time=night "night"
}
[ -f "$work/kit/studio/dash_drive.ini" ] || fail "the choice was not kept"

# one click the next time: the same choice; and a car file changed since the last build is built again before the drive
zip="$work/kit/build/dash911.zip"
cp "$zip" "$work/first.zip" || fail "no zip was built"
chmod u+w "$work/kit/art-generated/car_masks/frnt_mask.png"   # generated files are read-only: a person lifts that first
python3 -I "$(dirname "$0")/mask_poke.py" "$work/kit/art-generated/car_masks/frnt_mask.png" 40 40 8 8 90 || fail "the outside change of the mask"
drive "$work/kit" "patience:10,ui-click:dash_drive" && {
    has env TNFS_SCREEN=16:10 "the kept window"
    has env TNFS_WIPERS=1 "the kept rain"
    has cfg light_time=night "the kept night"
}
cmp -s "$zip" "$work/first.zip" && fail "the drive took the last build's zip, not the car as it is now"

# one of the game's own cars (no package to build): by day, dry, 21:9
drive "$work/cars/p911" "patience:10,ui-click:dash_options,patience:2,ui-click:dash_screen_21_9,ui-click:dash_go" && {
    has env TNFS_VIEW=0 "an original car's dash view"
    has env TNFS_SCREEN=21:9 "an original car's window"
    has cfg light_time=day "day"
    grep -q '^TNFS_WIPERS=' "$work/game.env" && fail "wipers on a dry day"
}

# Stop while the car is still being built: nothing is driven when the build ends
rm -f "$work/game.args"
TNFS_JOB_SLOW_MS=4000 studio "$work/kit" --game "$work/standin" --cd "$orig" --port-data "$data" --frames 4 --steps "patience:10,ui-click:dash_drive,status,ui-click:dash_stop,status,build-wait,status,patience:30,drive-wait:60000,status" || fail "Stop during the build: $(tail -15 "$work/log")"
[ "$(grep -c "^status: building the car" "$work/log")" -eq 2 ] || fail "Stop was not pressed while the car was being built: $(grep "^status\|^build-wait" "$work/log")"
[ -f "$work/game.args" ] && fail "the game started after Stop during the build"

[ "$failures" -eq 0 ] && echo "editor_dash_drive: ok"
exit "$failures"
