#!/bin/sh
# Original tracks as workspace projects (dep103 phase A), headless: Add the 16 from a fake data/ and art folder, open one (the Track light window on its own folder, the track fixed),
# the File menu of that room, the publish preview and the copy back into data/. The photo goes through a fake game; no CD data.
# usage: editor_original_track.sh EDITOR REPO MAKE_TEST_PSD MAKE_FAKE_TRI [a|b|c|d|e]
set -u
editor=$1 repo=$2 make_psd=$3 make_tri=$4
part=${5:-all}   # a: hub, old workspace, light flow, copy; b: test drive, 854 px layout; c: masks, publish, photos and the open window's poll; d: PNGs edited by hand, the masks buttons, repo folder, main menu, the real CD's textures; all: the four (four ctest tests run them side by side)
case $part in all | a | b | c | d | e) ;; *) echo "FAIL: part $part is not a, b, c, d, e or all" >&2; exit 1 ;; esac
want() { [ "$part" = all ] || [ "$part" = "$1" ]; }
stamp() { echo "editor_original_track[$part]: $* at ${SECONDS}s" >&2; }
work=$(mktemp -d)
trap '[ -z "${poll_pid:-}" ] || kill -9 "$poll_pid" 2>/dev/null; rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

mkdir -p "$work/data/track_light" "$work/art/AL1" "$work/ws" "$work/cd/SIMDATA/MISC" "$work/tmp"
export TMPDIR="$work/tmp/"
for t in AL1 AL2 AL3 CL1 CL2 CL3 CY1 CY2 CY3 TR1 TR2 TR3 TR4 TR5 TR6 TR7; do
    printf '# tnfs track light 2\ntrack %s\n' "$t" > "$work/data/track_light/$t.txt"
    "$make_tri" "$work/cd/SIMDATA/MISC/$t.TRI" 200 || { echo "FAIL: no fake TRI for $t" >&2; exit 1; }   # the Studio reads a track's node count from its TRI
done
"$make_psd" "$work/art/AL1/scenery_00.psd" paint; "$make_psd" "$work/art/AL1/slot_00.psd" lamps; "$make_psd" "$work/art/AL1/slot_01.psd" empty; printf psd > "$work/art/AL1/slot_00.before-x.psd"
cat > "$work/fake_game" <<'SH'
#!/bin/sh
shot=
while [ $# -gt 0 ]; do case $1 in --screenshot) shot=$2; shift;; esac; shift; done
if [ -n "${FAKE_RECORD:-}" ]; then { echo "masks=${TNFS_TRACK_MASKS:-}"; for f in "${TNFS_TRACK_MASKS:-/nonexistent}"/*/*.png; do [ -f "$f" ] && echo "$(basename "$f") $(cksum < "$f")"; done; } > "$FAKE_RECORD"; fi
cp "$FAKE_PICTURE" "$shot"
SH
chmod +x "$work/fake_game"
# the photo's picture, made once: making it in each photo took most of the photo's time (0.7 s on an old Mac, a copy 0.2 s)
export FAKE_PICTURE="$work/picture.ppm"
printf 'P6\n1280 960\n255\n' > "$FAKE_PICTURE"
head -c 3686400 /dev/zero | LC_ALL=C tr '\000' '\100' >> "$FAKE_PICTURE"
run() { "$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u" --workspace "$work/ws" --port-data "$work/data" --art-dir "$work/art" --window 1280x800 "$@"; }
run_bg() { exec "$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u" --workspace "$work/ws" --port-data "$work/data" --art-dir "$work/art" --window 1280x800 "$@"; }   # the same, started in the background: exec makes $! the editor itself, so a kill reaches it (killing the function's subshell left the editor running)

if want a; then
# the hub: the workspace is the hub's; adding makes the sixteen
out=$(run --frames 4 --steps print-menu,add-originals,print-workspace 2>&1) || fail "add-originals: $out"
echo "$out" | grep -q '^file: Workspace | Open car... | Open track... | Settings... | Quit$' || fail "the hub's File menu: $out"
echo "$out" | grep -q '^tracks: AL1 AL2 AL3 CL1 CL2 CL3 CY1 CY2 CY3 TR1 TR2 TR3 TR4 TR5 TR6 TR7$' || fail "the 16 originals are listed: $out"
for f in light/track_light/CL1.txt original.ini; do [ -f "$work/ws/tracks/CL1/$f" ] || fail "CL1 has no $f"; done
[ -f "$work/ws/tracks/AL1/art-source/masks/scenery_00.psd" ] || fail "the PSD was not copied"
[ -f "$work/ws/tracks/AL1/art-source/masks/slot_00.before-x.psd" ] && fail "a PSD backup was copied"
[ -f "$work/art/AL1/scenery_00.psd" ] || fail "the original PSD is gone from the art folder"

# a workspace made before the new light format: its track folders hold the old light files (light/track/<T>.txt and light/track_light/<T>{A,B,C,N}.txt).
# opening it from the Edit tweak list puts the one new file in and takes the old ones away; Apply then finds the file and has nothing to publish
mkdir -p "$work/oldws/tracks/CL1/light/track" "$work/oldws/tracks/CL1/light/track_light"
printf 'old\n' > "$work/oldws/tracks/CL1/light/track/CL1.txt"
for t in A B C N; do printf 'old\n' > "$work/oldws/tracks/CL1/light/track_light/CL1$t.txt"; done
cp "$work/ws/tracks/CL1/original.ini" "$work/oldws/tracks/CL1/original.ini" || fail "no original.ini to copy for the old workspace"
out=$("$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u2" --workspace "$work/oldws" --port-data "$work/data" --art-dir "$work/art" --window 1280x800 --frames 4 --steps tweak-open-row:CL1,status 2>&1) || fail "Open on an old workspace's CL1: $out"
echo "$out" | grep -q "^status: tweak CL1: " || fail "Open did not say what it did: $out"
[ -f "$work/oldws/tracks/CL1/light/track_light/CL1.txt" ] || fail "the old workspace did not get the one light file"
[ -f "$work/oldws/tracks/CL1/light/track/CL1.txt" ] && fail "the old light file light/track/CL1.txt is still there"
for t in A B C N; do [ -f "$work/oldws/tracks/CL1/light/track_light/CL1$t.txt" ] && fail "the old light file CL1$t.txt is still there"; done
out=$("$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u2" --workspace "$work/oldws" --port-data "$work/data" --art-dir "$work/art" --window 1280x800 --frames 4 --steps open-original:3,repo-ask,print-original 2>&1) || fail "open on the old workspace: $out"
echo "$out" | grep -q 'the project has no track_light' && fail "Copy to game repo finds no light file in the old workspace after Add originals: $out"
echo "$out" | grep -q '^preview: CL1:.*1 unchanged' || fail "the old workspace's CL1 has something to publish after Add originals: $out"

# open one: the Tracks room, its own light folder, the track fixed; the copy item is there
out=$(run --frames 4 --steps open-original:3,repo-ask,print-original,print-menu 2>&1) || fail "open-original: $out"
echo "$out" | grep -q "^original: $work/ws/tracks/CL1$" || fail "the original track is open: $out"
echo "$out" | grep -q "^light: $work/ws/tracks/CL1/light$" || fail "the light folder is the track's own: $out"
echo "$out" | grep -q '^track: CL1 time: B$' || fail "CL1 at day: $out"
echo "$out" | grep -q '^file: New track... | Open track... | New track from an original... | Open recent | Settings... | Save | Main menu | Quit$' || fail "the room's File menu: $out"
echo "$out" | grep -q '^preview: CL1:.*1 unchanged' || fail "an untouched track has nothing to publish: $out"

# an edited light file: the preview names it, Copy writes it into data/ and nothing else
printf 'time N\nbrightness 0 5 120\n' >> "$work/ws/tracks/CL1/light/track_light/CL1.txt"
out=$(run --frames 4 --steps open-original:3,repo-ask,print-original,repo-copy,repo-ask,print-original 2>&1) || fail "publish: $out"
echo "$out" | grep -q 'track_light/CL1.txt changed (+2 -0 lines)' || fail "the preview names the edited file: $out"
grep -q '^brightness 0 5 120$' "$work/data/track_light/CL1.txt" || fail "data/ did not get the edited file"
echo "$out" | grep -q '^status: copied to the game repo: 1 file written' || fail "the status says what was written: $out"
[ "$(grep -c brightness "$work/data/track_light/AL1.txt")" = 0 ] || fail "an untouched file was changed"

# the whole light flow of a user, on CL1: open it, change the sun, a brightness line, a tone, a lamp and a tunnel's look, Save, open it again (the lines are there), take a tone away,
# Save, Copy to the game repo: data/ gets the edited file, line for line what the workspace has, and no other track's file changes
: > "$work/ws/tracks/CL1/light/track_light/CL1.txt"
printf '# tnfs track light 2\ntrack CL1\ntunnel 10 20\n\ntime B\n  sun 150 50 55\n  tunnel_look 100\n' > "$work/ws/tracks/CL1/light/track_light/CL1.txt"
before=$(cksum < "$work/ws/tracks/CL1/light/track_light/CL1.txt")
out=$(run --frames 4 --steps open-original:3,sun:120,30,70,light-bright:50,light-tone:64,light-lamp:150,tunnel-lamps:0,200,light-print,save,light-print 2>&1) || fail "user flow, edit: $out"
echo "$out" | grep -q '^light: CL1 nodes [0-9]* time B (unsaved) tunnels 1 looks 2 lamps 1 brightness 1 tones 1 .*sun 120 30 70$' || fail "the edits are not in the window's model: $(echo "$out" | grep '^light:')"
echo "$out" | grep '^light:' | tail -1 | grep -q '(unsaved)' && fail "Save left the unsaved mark: $(echo "$out" | grep '^light:')"
f=$work/ws/tracks/CL1/light/track_light/CL1.txt
for line in '  sun 120 30 70' '  lamp 0 150' '  tone 0 20 road 404040:60' '  tunnel_look 10 20 lamps 200' ; do grep -q "^$line" "$f" || fail "Save did not write '$line': $(cat "$f")"; done
grep -q '^  brightness 0 50 50' "$f" || fail "Save did not write the brightness line: $(cat "$f")"
[ "$(cksum < "$f")" != "$before" ] || fail "Save changed nothing"
out=$(run --frames 4 --steps open-original:3,light-print,light-remove:1,light-print,save,light-print 2>&1) || fail "user flow, reopen: $out"
echo "$out" | grep '^light:' | head -1 | grep -q 'lamps 1 brightness 1 tones 1 ' || fail "the saved lines were not read back when the track was opened again: $(echo "$out" | grep '^light:')"
echo "$out" | grep '^light:' | tail -1 | grep -q 'brightness 1 tones 0 ' || fail "Remove did not take the tone away: $(echo "$out" | grep '^light:')"
grep -q '^  tone ' "$f" && fail "the removed tone is still in the file: $(cat "$f")"
out=$(run --frames 4 --steps open-original:3,repo-ask,print-original,repo-copy 2>&1) || fail "user flow, copy: $out"
echo "$out" | grep -q 'track_light/CL1.txt changed' || fail "the preview does not name the edited file: $out"
cmp -s "$f" "$work/data/track_light/CL1.txt" || fail "data/ does not have the edited file, line for line: $(cat "$work/data/track_light/CL1.txt")"
[ "$(grep -c '^  sun\|lamp' "$work/data/track_light/AL1.txt")" = 0 ] || fail "another track's file was changed"
fi

if want b; then
[ "$part" = all ] || run --frames 4 --steps add-originals >/dev/null 2>&1 || fail "part b: add-originals"   # part b alone starts from the sixteen the hub makes
stamp "part b starts"
# the test drive in the Track light window (light tuning design, piece 1): the game in a window beside Studio, the working copy in front of the files, weather and stop
cat > "$work/live_game" <<'SH'
#!/bin/sh
if [ "$TNFS_LIGHT_EDIT" = 1 ]; then   # the drive, not the photos the window also takes
  while [ $# -gt 0 ]; do [ "$1" = --user ] && user=$2; [ "$1" = --car ] && car=$2; shift; done
  echo "edit=$TNFS_LIGHT_EDIT time=$TNFS_LIGHT_TIME weather=$TNFS_WEATHER video=$SDL_VIDEO_DRIVER view=$TNFS_VIEW car=$car" > "$LIVE_RECORD"
  cat "$user/port.cfg" "$user/restomod.cfg" > "$LIVE_RECORD.cfg"
  echo "stand-in: started"   # the editor reads the game's output: its first line is how drive-ready knows the game is up (the record above is written)
else
  exit 0   # a photo: nothing to wait for (a run would sit out the 30 s)
fi
sleep 30
SH
chmod +x "$work/live_game"
export LIVE_RECORD="$work/live_record"
rm -f "$LIVE_RECORD"
out=$(run --game "$work/live_game" --frames 40 --steps open-original:0,light-weather:2,light-drive,drive-ready:4000,print-drive,drive-stop,print-drive 2>&1) || fail "test drive: $out"
echo "$out" | grep -q '^drive-ready: ready after [0-9]* frames: stand-in: started$' || fail "the game did not say it was up before Stop: $(echo "$out" | grep '^drive-ready')"
echo "$out" | grep -q '^drive: running AL1 B node 12 rain$' || fail "the drive did not run on AL1, day, node 12 (a stage starts at 12), rain: $(echo "$out" | grep '^drive:')"
echo "$out" | grep -q '^drive: failed AL1 B node 12 rain$' || fail "Stop did not end the drive: $(echo "$out" | grep '^drive:')"
echo "$out" | grep -q '^drive why: $' || fail "a Stop was reported as a failure: $(echo "$out" | grep '^drive why')"
grep -q 'edit=1 time=day weather=rain video= ' "$LIVE_RECORD" || fail "the game was not started with the light editor, the day and the rain (and a real window): $(cat "$LIVE_RECORD" 2>&1)"
# the drive's picture is the same whatever the person's files say: Restomod, 16:9, the player's render scale (2 here: no player folder), the effects on; the preview's camera
grep -q '^profile=restomod$' "$LIVE_RECORD.cfg" && grep -q '^format=16:9$' "$LIVE_RECORD.cfg" && grep -q '^render_scale=2$' "$LIVE_RECORD.cfg" && grep -q '^lamp_flares=1$' "$LIVE_RECORD.cfg" && grep -q '^sun_shadow=1$' "$LIVE_RECORD.cfg" || fail "the drive's scratch settings are not Restomod 16:9 at the player's scale 2 with the effects on: $(cat "$LIVE_RECORD.cfg" 2>&1)"
grep -q 'view=1 ' "$LIVE_RECORD" || fail "the drive did not start in the preview's camera: $(cat "$LIVE_RECORD" 2>&1)"
out=$(run --game "$work/live_game" --frames 40 --steps open-original:0,light-drive,drive-ready:4000,light-bright:40,drive-ready:4000,print-drive,drive-stop 2>&1) || fail "test drive edit: $out"
echo "$out" | grep -q '^drive copy: brightness 0 50 40' || fail "an edit made while the game runs did not reach the drive's copy of the file: $(echo "$out" | grep '^drive')"
out=$(run --game /no/such/game --frames 10 --steps open-original:0,light-drive 2>&1) && fail "a drive started without a game: $out"
echo "$out" | grep -q "the game's program is not there" || fail "no game: the refusal does not say so: $out"

# the laptop's 854 px window, a fresh layout: the three panels share the width, none squeezed (the masks table's columns are checked in the captures)
out=$(run --window 854x560 --reset-layout --frames 30 --steps open-original:0,layout-settled:4000,print-panels 2>&1) || fail "854 px layout: $out"
echo "$out" | grep -q '^layout: settled after' || fail "the reset layout did not settle: $(echo "$out" | grep '^layout')"
masks_w=$(echo "$out" | grep '^widths:' | sed -n 's/.*\[Track masks \([0-9]*\)\].*/\1/p')
[ -n "$masks_w" ] && [ "$masks_w" -ge 250 ] || fail "the Track masks panel is $masks_w px wide in an 854 px window (250 needed): $(echo "$out" | grep '^widths:')"
fi

if want c; then
[ "$part" = all ] || run --frames 4 --steps add-originals >/dev/null 2>&1 || fail "part c: add-originals"   # part c alone starts from the sixteen the hub makes, as part b does
[ "$part" = all ] || run --window 854x560 --reset-layout --frames 30 --steps open-original:0,layout-settled:4000 >/dev/null 2>&1 || fail "part c: the 854 px layout"   # the dock the layout check of part b leaves, which the clicks below rely on
stamp "part c starts"
out=$(run --frames 4 --steps open-original:0,masks-print 2>&1) || fail "masks-print: $out"
echo "$out" | grep -q '^masks: 3 to_make 0 edited 0$' || fail "three masks, all made: $out"
echo "$out" | grep -q '^mask scenery_00: ok, 4x1, 2 reflective, 0 lamps$' || fail "scenery_00 ok: $out"
echo "$out" | grep -q '^mask slot_00: ok, 4x1, 1 reflective, 1 lamps$' || fail "slot_00 has its lamp: $out"
echo "$out" | grep -q '^mask slot_01: no mask painted in the PSD, 4x1, 0 reflective, 0 lamps$' || fail "an empty mask layer is not a source: $out"
[ -f "$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png" ] || fail "scenery_00.png was not made"
[ -f "$work/ws/tracks/AL1/art-generated/track_masks/slot_01.png" ] && fail "a PNG was made from an empty mask layer"
# a click on a row of the Texture table is quick on a slow volume: it reads at most its one PNG and never the game's whole track file again (a click once opened and decoded it, a freeze of seconds
# on a network volume); only the scan (opening the track, Re-scan) reads the file
out=$(run --frames 4 --steps open-original:0,masks-print,masks-reads,mask-select:0,mask-select:2,mask-select:0,mask-select:2,mask-select:0,masks-reads 2>&1) || fail "clicks: $out"
opens_before=$(echo "$out" | sed -n 's/^masks reads: fam opens \([0-9]*\), files [0-9]*$/\1/p' | sed -n 1p)
opens_after=$(echo "$out" | sed -n 's/^masks reads: fam opens \([0-9]*\), files [0-9]*$/\1/p' | sed -n 2p)
files_before=$(echo "$out" | sed -n 's/^masks reads: fam opens [0-9]*, files \([0-9]*\)$/\1/p' | sed -n 1p)
files_after=$(echo "$out" | sed -n 's/^masks reads: fam opens [0-9]*, files \([0-9]*\)$/\1/p' | sed -n 2p)
[ -n "$opens_before" ] && [ -n "$opens_after" ] || fail "no reads line: $out"
[ "$opens_after" = "$opens_before" ] || fail "five clicks read the game's track file again ($opens_before -> $opens_after fam opens): $out"
[ $((files_after - files_before)) -le 5 ] || fail "five clicks read more than a PNG each ($files_before -> $files_after files): $out"
out=$(run --frames 4 --steps "open-original:0,masks-print,masks-reads,ui-focus:Track masks,ui-click:tmask_rescan,masks-reads" 2>&1) || fail "re-scan: $out"
a=$(echo "$out" | sed -n 's/^masks reads: fam opens \([0-9]*\), files [0-9]*$/\1/p' | sed -n 1p)
b=$(echo "$out" | sed -n 's/^masks reads: fam opens \([0-9]*\), files [0-9]*$/\1/p' | sed -n 2p)
[ "$b" -gt "$a" ] || fail "Re-scan did not read the track's file again ($a -> $b): $out"

# copy to game repo lists the PNGs, the copy puts them in data/track_masks/<TRACK>/ and a second one finds nothing to do
out=$(run --frames 4 --steps open-original:0,repo-ask,print-original,repo-copy,repo-ask,print-original 2>&1) || fail "publish masks: $out"
echo "$out" | grep -q 'track_masks/AL1/scenery_00.png new' || fail "the preview lists the new PNG: $out"
[ -f "$work/data/track_masks/AL1/slot_00.png" ] && [ -f "$work/data/track_masks/AL1/scenery_00.png" ] || fail "the PNGs are not in data/track_masks/AL1"
echo "$out" | grep -q '^preview: AL1: *3 unchanged' || fail "after publishing nothing is left to publish: $out"
out=$(run --frames 4 --steps check-originals 2>&1) || fail "check-originals: $out"
echo "$out" | grep -q '^originals: 16 tracks, 2 masks: 2 equal, 0 differ, 0 new in the workspace; acceptance: 0 differences outside art-source/masks$' || fail "the migration check: $out"

# the photo shows the workspace's masks (TNFS_TRACK_MASKS), and a PSD retouched in Photoshop shows in the next photo.
# The photo is a game run of its own that can end after the editor's frames do (a slow machine): the record is waited for by what it must say, at most 90 s of the clock, never read at once
export FAKE_RECORD="$work/record"
# retouch KIND: AL1's scenery_00 PSD saved again with KIND's mask. Its PNG is dated long ago first, so the PSD is the newer of the two (what makes a PNG out of date) however quick the machine is
retouch() {
    touch -t 200001010000 "$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png" || fail "no scenery_00.png to date"
    "$make_psd" "$work/ws/tracks/AL1/art-source/masks/scenery_00.psd" "$1"
}
record_has() {   # record_has LINE: 0 once the fake game's record holds that line
    end=$((SECONDS + 90))
    while [ "$SECONDS" -lt "$end" ]; do
        grep -q "^$1\$" "$work/record" 2>/dev/null && return 0
        sleep 0.2
    done
    return 1
}
out=$(run --frames 20 --steps open-original:0 2>&1) || fail "photo masks: $out"
want=$(cksum < "$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png")
record_has "scenery_00.png $want" || fail "the photo's scenery_00 mask is not the workspace's: $(cat "$work/record" 2>/dev/null)"
grep -q '^masks=.' "$work/record" 2>/dev/null || fail "the photo was not given the workspace's masks: $(cat "$work/record" 2>/dev/null)"
before=$(grep '^scenery_00.png' "$work/record")
retouch lamps   # retouched and saved: newer than its PNG
# the frame the track opens in is slow (stall: longer than the photo's settle time), as on a loaded machine: the photo must still be taken after the masks are made again, not on the next frame before them
out=$(run --frames 20 --steps open-original:0,stall:700 2>&1) || fail "photo after a retouch: $out"
want=$(cksum < "$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png")
record_has "scenery_00.png $want" || fail "the photo's mask is not the regenerated PNG: $(grep '^scenery_00.png' "$work/record")"
after=$(grep '^scenery_00.png' "$work/record")
[ -n "$after" ] && [ "$after" != "$before" ] || fail "a retouched PSD did not change the mask in the photo: $before -> $after"
retouch paint   # back to the first mask for what follows
run --frames 4 --steps open-original:0,masks-print > /dev/null 2>&1
# the window open: a PSD saved while the editor runs (no new run) is seen by the panel's poll: its status says so, the PNG is made again and so is the photo
png="$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png"
before_png=$(cksum < "$png")
run_bg --frames 7000 --steps open-original:0,poll-wait:90 > "$work/poll.out" 2>&1 &
poll_pid=$!
for _ in $(seq 1 120); do grep -q '^poll: watching' "$work/poll.out" && break; sleep 0.5; done
grep -q '^poll: watching' "$work/poll.out" || { kill -9 "$poll_pid" 2>/dev/null; fail "the window did not start watching: $(cat "$work/poll.out")"; }
retouch lamps   # saved again while the window is open ("poll: watching" is said after the panels have read the PSDs' dates, so this save is after what they saw)
for _ in $(seq 1 120); do
    [ "$(cksum < "$png")" != "$before_png" ] && grep -q '^poll: .*a PSD was saved again' "$work/poll.out" && grep -q "^scenery_00.png $(cksum < "$png")\$" "$work/record" && break
    sleep 0.5
done
kill -9 "$poll_pid" 2>/dev/null; wait "$poll_pid" 2>/dev/null   # -9: the editor did not end on SIGTERM
grep -q '^poll: .*a PSD was saved again' "$work/poll.out" || fail "the open window did not notice the saved PSD: $(cat "$work/poll.out")"
[ "$(cksum < "$png")" != "$before_png" ] || fail "the open window did not make the PNG again"
grep -q "^scenery_00.png $(cksum < "$png")\$" "$work/record" || fail "the open window's photo did not show the new PNG: $(cat "$work/record")"
retouch paint   # back to the first mask for what follows
run --frames 4 --steps open-original:0,masks-print > /dev/null 2>&1
unset FAKE_RECORD

fi

if want d || want e; then
# parts d and e alone start as part c leaves things for what follows: the sixteen, the dock of the 854 px check, the PNGs made from the PSDs (the first mask, "paint") and published into data/
if [ "$part" = d ] || [ "$part" = e ]; then
    run --frames 4 --steps add-originals >/dev/null 2>&1 || fail "part $part: add-originals"
    run --window 854x560 --reset-layout --frames 30 --steps open-original:0,layout-settled:4000 >/dev/null 2>&1 || fail "part $part: the 854 px layout"
    out=$(run --frames 4 --steps open-original:0,masks-print,repo-ask,repo-copy 2>&1) || fail "part $part: the PNGs made and published: $out"
    [ -f "$work/data/track_masks/AL1/scenery_00.png" ] || fail "part $part: data/ has no scenery_00.png to compare with: $out"
fi
edited_png="$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png"
fi

if want d; then
stamp "part d starts"

# a PNG changed by hand is kept and says so; Regenerate from PSD puts the PSD's mask back
python3 - "$work/ws/tracks/AL1/art-generated/track_masks/scenery_00.png" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
row = b"\x00" + bytes([255, 255, 255, 255])
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 1, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(row)) + chunk(b"IEND", b""))
PY
out=$(run --frames 4 --steps open-original:0,masks-print 2>&1) || fail "edited: $out"
echo "$out" | grep -q '^masks: 3 to_make 0 edited 1$' || fail "one PNG is edited by hand: $out"
echo "$out" | grep -q '^mask scenery_00: edited by hand, 4x1, 4 reflective' || fail "it is kept as it is: $out"
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask_only,masks-print,status" 2>&1) || fail "the status of an edited mask: $out"
echo "$out" | grep -qF 'masks: 1 PNG edited by hand, kept as they are (Update this mask from its PSD makes it again)' || fail "the words about a PNG edited by hand name the button as it is: $out"
# Update masks from PSD on the edited one asks first (Replace / Keep / Cancel, as a car's does): Cancel and Keep leave the PNG byte for byte as it is, Replace puts the PSD's mask back
cp "$edited_png" "$work/edited_scenery.png"
for answer in tmask_cancel tmask_keep; do
    out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask2_row,ui-click:tmask_regen,ui-click:$answer,masks-print" 2>&1) || fail "$answer: $out"
    cmp -s "$edited_png" "$work/edited_scenery.png" || fail "$answer in the question changed the PNG edited by hand: $out"
    echo "$out" | grep -q '^masks: 3 to_make 0 edited 1$' || fail "$answer: the PNG is still edited by hand: $out"
done
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask2_row,ui-click:tmask_regen,ui-click:tmask_replace,masks-print" 2>&1) || fail "regenerate (the row, Update masks from PSD and Replace clicked): $out"
cmp -s "$edited_png" "$work/edited_scenery.png" && fail "Replace did not replace the PNG: $out"
echo "$out" | grep -q '^masks: 3 to_make 0 edited 0$' || fail "Replace makes it again from the PSD: $out"
echo "$out" | grep -q '^mask scenery_00: ok, 4x1, 2 reflective' || fail "the PSD's mask is back: $out"
# a mask that was not edited is made again at once, with no question
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask2_row,ui-click:tmask_regen,masks-print" 2>&1) || fail "regenerate an unedited mask: $out"
echo "$out" | grep -q '^masks: 3 to_make 0 edited 0$' || fail "an unedited mask is made again with no question: $out"
fi

if want e; then
stamp "part e starts"
# the window's own buttons (as a car's Masks tab has them): the two folders shown in the Finder, Update masks from PSD for all of them (asking first about the PNGs edited by hand), Re-scan,
# and the list of changes against the game repo (--port-data); the PNG edited by hand is scenery_00 again
python3 - "$edited_png" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
row = b"\x00" + bytes([255, 255, 255, 255])
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 1, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(row)) + chunk(b"IEND", b""))
PY
cp "$edited_png" "$work/edited_scenery.png"
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask_show_psd,ui-click:tmask_show_png" 2>&1) || fail "show folders: $out"
echo "$out" | grep -qxF "reveal: $work/ws/tracks/AL1/art-source/masks" || fail "Show PSD folder asks for the track's art-source/masks: $out"
echo "$out" | grep -qxF "reveal: $work/ws/tracks/AL1/art-generated/track_masks" || fail "Show masks folder asks for the track's art-generated/track_masks: $out"
for answer in tmask_all_cancel tmask_all_keep; do
    out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask_update,ui-click:$answer,masks-print" 2>&1) || fail "update, $answer: $out"
    cmp -s "$edited_png" "$work/edited_scenery.png" || fail "update, $answer: the PNG edited by hand was replaced: $out"
    echo "$out" | grep -q '^masks: 3 to_make 0 edited 1$' || fail "update, $answer: the PNG is still edited by hand: $out"
done
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask_rescan,status" 2>&1) || fail "re-scan: $out"
echo "$out" | grep -q '^status: masks: scanned again (3 textures)$' || fail "Re-scan says it scanned the folder again: $out"
out=$(run --frames 4 --steps "open-original:0,masks-changes" 2>&1) || fail "changes: $out"
echo "$out" | grep -q '^changes: ' && echo "$out" | grep -q 'track_masks/AL1/scenery_00.png' || fail "the list of changes against the game repo names the mask: $out"
out=$(run --frames 4 --steps "open-original:0,ui-focus:Track masks,ui-click:tmask_update,ui-click:tmask_all_replace,masks-print" 2>&1) || fail "update, replace: $out"
cmp -s "$edited_png" "$work/edited_scenery.png" && fail "update, Replace did not replace the PNG edited by hand: $out"
echo "$out" | grep -q '^masks: 3 to_make 0 edited 0$' || fail "update, Replace makes every PNG from its PSD: $out"
echo "$out" | grep -q '^mask scenery_00: ok, 4x1, 2 reflective' || fail "update, Replace: the PSD's mask is back: $out"

# without the game repo's data/ (--port-data) print-repo says none; the room's File menu has no copy item either way: Apply is in the Tweak panel
out=$("$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u" --workspace "$work/ws" --window 1280x800 --frames 4 --steps open-original:3,print-menu,print-repo 2>&1) || fail "no repo: $out"
echo "$out" | grep -q 'Copy to game repo' && fail "the room's File menu still has Copy to game repo: $out"
echo "$out" | grep -q '^repo data: none$' || fail "no repo data is given: $out"
# the repo folder chosen: a folder without car_masks/ and track_light/ is refused, the repo's data/ (or the repo itself) is kept
mkdir -p "$work/notrepo" "$work/repo2/data/car_masks" "$work/repo2/data/track_light"
bare() { "$editor" --game "$work/fake_game" --cd "$work/cd" --user "$work/u" --workspace "$work/ws" --art-dir "$work/art" --window 1280x800 "$@"; }
out=$(TNFS_STUDIO_PICK="$work/notrepo" bare --frames 4 --steps open-original:3,repo-choose,status,print-repo 2>&1) || fail "repo refused: $out"
echo "$out" | grep -q 'is not the repo.s data/' || fail "a folder without car_masks/ and track_light/ is refused: $out"
echo "$out" | grep -q '^repo data: none$' || fail "nothing changed after a refusal: $out"
out=$(TNFS_STUDIO_PICK="$work/repo2" bare --frames 4 --steps open-original:3,repo-choose,status,print-repo,print-menu 2>&1) || fail "repo chosen: $out"
echo "$out" | grep -q "^repo data: $work/repo2/data$" || fail "the repo's data/ is kept when the repo is chosen: $out"
out=$(run --frames 4 --steps print-repo 2>&1) || fail "repo: $out"
echo "$out" | grep -q "^repo data: $work/data$" || fail "--port-data is the repo data: $out"

# Main menu goes back to the hub and the plain light folder comes back
out=$(run --frames 4 --steps open-original:3,main-menu,print-menu,print-original 2>&1) || fail "main-menu: $out"
echo "$out" | grep -q '^room: hub$' || fail "Main menu returns to the hub: $out"
echo "$out" | grep -q '^original: none$' || fail "no original is open on the hub: $out"
echo "$out" | grep -q "^light: $work/data$" || fail "the light folder is the game's data/ again: $out"

# with the game's files: Track masks lists EVERY texture of the track, those with no mask too (a texture the PNG is not for); only the real-CD blocks skip in CI
if [ -r "$repo/original/SIMDATA/ETRACKFM/AL1_001.FAM" ]; then
    mkdir -p "$work/real/ws" "$work/real/u"
    real() { "$editor" --game /bin/true --cd "$repo/original" --user "$work/real/u" --workspace "$work/real/ws" --port-data "$repo/data" --window 1280x800 "$@"; }
    real --frames 6 --steps add-originals >/dev/null 2>&1 || fail "real add-originals"
    mkdir -p "$work/real/ws/tracks/AL1/art-generated/track_masks"
    cp "$repo/data/track_masks/AL1/scenery_00.png" "$work/real/ws/tracks/AL1/art-generated/track_masks/" || fail "no scenery_00.png in data/"
    out=$(real --frames 20 --steps open-original:0,masks-print,masks-only:1 --shot "$work/real/masks.png" 2>&1) || fail "real masks-print: $out"
    n=$(echo "$out" | sed -n 's/^masks: \([0-9]*\) .*/\1/p')
    [ "${n:-0}" -gt 20 ] || fail "AL1's textures are not all listed: $out"
    echo "$out" | grep -q '^mask scenery_00: PNG is the source, 53x127, [1-9][0-9]* reflective' || fail "the texture with a mask says so: $out"
    echo "$out" | grep -q '^mask slot_00: no mask, 128x256, 0 reflective, 0 lamps$' || fail "a texture with no mask is a row: $out"
    [ -s "$work/real/masks.png" ] || fail "no picture of the Masks panel with With mask only"
fi

fi

stamp "end"
[ $failures -eq 0 ] && echo "editor_original_track: ok"
exit $failures
