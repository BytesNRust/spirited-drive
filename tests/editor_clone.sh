#!/bin/sh
# Clone, headless, as the author does it: the start screen's Clone... window makes a car from one of the game's, a track from an original's road, and a copy of a project of one's own, under the
# name typed, and opens it; New > Car (the empty car) is editor_empty_car.sh's; a whole track is a kit of all its stages. Needs the player's game files (original/): skipped without them.
# usage: editor_clone.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
# a failure also says which check it was, in a GATE-LOG line (tools/ci_gate_notes.sh prints it in the Gate's public log): our own words up to the first colon, never the output after it
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); gate_msg="$*"; echo "GATE-LOG: editor_clone: ${gate_msg%%:*}"; }
# and what held the window, for how long: Studio's own words (status_log.c), no name of a file in them
gate_stalls() { grep -oE "[A-Za-z ]*stopped( the window)? for [0-9.]+ s" "$work/log" | head -5 | sed 's/^/GATE-LOG: editor_clone: stall: /'; }
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
# how a run ended: its exit code, the --steps line that gave up (no status text, it can name a file) and a sanitizer's kind of error
gate_end() { { echo "exit $1"; grep -oE -e '--steps[: ][^(]*' "$work/log" | head -3; grep -oE '(SUMMARY: [A-Za-z]+Sanitizer: [a-z-]+|runtime error: .{0,80}|ImGui reported [0-9]+ errors?)' "$work/log" | head -3; } | sed 's/^/GATE-LOG: editor_clone: ended: /'; }
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
typed() { echo "ui-click:wizard_name,patience:5,ui-text:$1,patience:5,ui-click:wizard_create,patience:30,title"; }

# a car from one of the game's (the first: the Supra)
run "ui-click:origin_clone,patience:10,$(typed 'Red one')" || fail "Clone of a game car: $(tail -3 "$work/log")"
grep -q '^title: .*red-one' "$work/log" || fail "the cloned car is not the one open: $(tail -3 "$work/log")"
for line in id=red-one 'name=Red one' sound_from=supra type=car; do
    grep -qx "$line" "$ws/cars/red-one/mod.ini" 2>/dev/null || fail "mod.ini lacks $line"
done
grep -qx "base=TSUPRA" "$ws/cars/red-one/studio/origin.ini" 2>/dev/null || fail "the car does not say what it was made from"

# its card is the donor's photo, which is the CD's: the zip to share carries the generic card in its place, and says so
cp "$ws/cars/red-one/card.png" "$work/donor-card.png"
run "ui-click:origin_clone,patience:10,$(typed 'Red zip'),build-wait,zip-ask,zip-write,patience:10" || fail "Zip of a cloned car: $(tail -5 "$work/log")"
shared=$(/bin/ls "$ws"/cars/red-zip/build/red-zip-*.zip 2>/dev/null | head -1)
[ -n "$shared" ] || fail "no zip to share: $(tail -5 "$work/log")"
unzip -p "$shared" card.png >"$work/shared-card.png" || fail "the zip to share has no card.png"
cmp -s "$work/shared-card.png" "$ws/cars/red-zip/card.png" && fail "the zip to share carries the CD's photo"
[ "$(wc -c <"$work/shared-card.png")" -lt 4000 ] || fail "the zip to share's card is not the generic one"
grep -q "zip-ask: .*generic card" "$work/log" || fail "no word that the zip's card is the generic one: $(grep '^zip' "$work/log")"
cmp -s "$ws/cars/red-zip/card.png" "$work/donor-card.png" || fail "the kit's own card was changed"
# the same photo in other bytes (another copy of the CD, an older card writer): still the CD's, still kept out
python3 -c 'import sys,zlib,struct
p=sys.argv[1]; d=open(p,"rb").read(); out=d[:8]; idat=b""; at=8
def ch(t,b): return struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b))
while at<len(d):
    n=struct.unpack(">I",d[at:at+4])[0]; t=d[at+4:at+8]; b=d[at+8:at+8+n]; at+=12+n
    if t==b"IDAT": idat+=b; continue
    if t==b"IEND": out+=ch(b"IDAT",zlib.compress(zlib.decompress(idat),1))
    out+=ch(t,b)
open(p,"wb").write(out)' "$ws/cars/red-zip/card.png" || fail "the card was not packed again"
cmp -s "$ws/cars/red-zip/card.png" "$work/donor-card.png" && fail "the card packed again has the same bytes"
"$editor" "$ws/cars/red-zip" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --frames 6 --steps 'patience:30,zip-ask,zip-write,patience:10' >"$work/log" 2>&1 || fail "Zip of the repacked card: $(tail -5 "$work/log")"
shared=$(/bin/ls -t "$ws"/cars/red-zip/build/red-zip-*.zip | head -1)
unzip -p "$shared" card.png >"$work/shared-card.png" || fail "the zip to share has no card.png"
[ "$(wc -c <"$work/shared-card.png")" -lt 4000 ] || fail "the CD's photo in other bytes got into the zip to share"

# a track as the window offers it: the first original that can be copied (the open roads before TR1 are too long)
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,$(typed 'First')" || fail "Clone with the offered original: $(tail -3 "$work/log")"
grep -qx "base=TR1" "$ws/tracks/first/studio/origin.ini" 2>/dev/null || fail "the offered original cannot be copied: $(cat "$ws/tracks/first/studio/origin.ini" 2>&1)"

# another one from the list (the 11th base: TR2)
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_base,patience:5,ui-click:wizard_base_10,patience:5,$(typed 'Coast')" || fail "Clone of an original's road: $(tail -3 "$work/log")"
grep -qx 'name=Coast' "$ws/tracks/coast/project.ini" 2>/dev/null || fail "the track was not made"
grep -qx "base=TR2" "$ws/tracks/coast/studio/origin.ini" 2>/dev/null || fail "the track does not say what it was made from: $(cat "$ws/tracks/coast/studio/origin.ini" 2>&1)"

# a project of one's own, track and car: its own name and id, the source untouched
before=$(cksum < "$ws/tracks/coast/project.ini")
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_coast,patience:5,$(typed 'Coast two')" || fail "Clone of my track: $(tail -3 "$work/log")"
grep -q '^title: .*coast-two' "$work/log" || fail "the cloned track is not the one open: $(tail -3 "$work/log")"
grep -qx 'id=coast-two' "$ws/tracks/coast-two/project.ini" 2>/dev/null || fail "the clone has no id of its own"
grep -qx 'cloned_from=coast' "$ws/tracks/coast-two/studio/origin.ini" 2>/dev/null || fail "the clone does not say what it was cloned from"
grep -qx 'base=TR2' "$ws/tracks/coast-two/studio/origin.ini" 2>/dev/null || fail "the clone lost the original it comes from"
[ "$(cksum < "$ws/tracks/coast/project.ini")" = "$before" ] || fail "cloning changed the source"
run "ui-click:origin_clone,patience:10,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_red-one,patience:5,$(typed 'Red two')" || fail "Clone of my car: $(tail -3 "$work/log")"
grep -q '^title: .*red-two' "$work/log" || fail "the cloned car is not the one open: $(tail -3 "$work/log")"
grep -qx 'base=TSUPRA' "$ws/cars/red-two/studio/origin.ini" 2>/dev/null || fail "the clone lost the game car it comes from"
[ "$(grep '^stem=' "$ws/cars/red-two/mod.ini")" != "$(grep '^stem=' "$ws/cars/red-one/mod.ini")" ] || fail "two cars share a stem"

# the same id again: refused in words, the window stays
run "ui-click:origin_clone,patience:10,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_red-one,patience:5,ui-click:wizard_name,patience:5,ui-text:Red two,patience:5,ui-click:wizard_create,patience:10,ui-rect:wizard_create" || fail "a taken id: the window did not stay: $(tail -3 "$work/log")"

# a whole track (Coastal, the third of the three): a kit of all its stages, listed and opened, and its Zip builds it
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,ui-click:wizard_base,patience:5,ui-click:wizard_base_2,patience:5,$(typed 'Whole coast')" || fail "Clone of a whole track: $(tail -3 "$work/log")"
grep -q '^title: .*whole-coast' "$work/log" || fail "the whole clone is not the one open: $(tail -3 "$work/log")"
for line in id=whole-coast 'name=Whole coast' stem=WHOLECO traits_from=coastal; do
    grep -qx "$line" "$ws/tracks/whole-coast/mod.ini" 2>/dev/null || fail "the kit's mod.ini lacks $line: $(cat "$ws/tracks/whole-coast/mod.ini" 2>&1)"
done
grep -qx 'base=CL' "$ws/tracks/whole-coast/studio/origin.ini" 2>/dev/null || fail "the kit does not say what it was made from"
[ -f "$ws/tracks/whole-coast/stage3/road/nodes.tsv" ] || fail "the kit has no third stage"
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,$(typed 'Alps'),print-step,ui-click:deliver,patience:5,ui-click:track_build,patience:60" || fail "open and Zip of a kit: $(tail -5 "$work/log")"
grep -q '^step 0: Card' "$work/log" || fail "the kit's window has no Card step: $(grep '^step' "$work/log")"
[ -f "$ws/tracks/alps/build/alps.zip" ] || fail "Zip made no build/alps.zip: $(tail -5 "$work/log")"

# its Zip to share: the table first, then format 2 with none of the CD's files in it, and the version offered next is the one after
rm -rf "${ws:?}/tracks/alps"
zipping='ui-click:deliver,patience:5,ui-click:track_build,patience:60,print-zip,ui-click:zip_write,patience:60'
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,$(typed 'Alps'),$zipping,$zipping" || fail "Zip of a kit to share: $(tail -5 "$work/log")"
grep -q '^zip file: .* cd [0-9][0-9]* SIMDATA/' "$work/log" || fail "the table names no file of the CD: $(grep '^zip' "$work/log" | head -3)"
for v in 0.1 0.1.1; do
    shared="$ws/tracks/alps/build/alps-$v.zip"
    [ -f "$shared" ] || { fail "no alps-$v.zip to share: $(tail -5 "$work/log")"; continue; }
    unzip -l "$shared" | grep -q ' files\.ini$' || fail "alps-$v.zip lists no files of the CD"
    other=$(unzip -Z1 "$shared" | grep -vE '^(mod\.ini|files\.ini)$|^(patches|track_light|track_masks)/')
    [ -z "$other" ] || fail "alps-$v.zip holds files of the CD: $(echo "$other" | head -3)"
    unzip -p "$shared" mod.ini | grep -qx "version=$v" || fail "alps-$v.zip's card does not say $v"
done
grep -qx "version=0.1.1" "$ws/tracks/alps/mod.ini" || fail "the kit's card did not keep the version"
[ -f "$ws/tracks/alps/build/alps.zip" ] || fail "no build/alps.zip for Install and Drive"

# a whole track on a slow disk: Deliver > Zip builds it and makes the table with the window drawing
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 "$editor" "$ws/tracks/alps" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --frames 6 \
    --steps "ui-click:deliver,patience:120,ui-click:track_build,ui-hover:zip_preparing,0.5,ui-click:zip_cancel,print-messages" >"$work/log" 2>&1 || { rc=$?; fail "Zip of a whole track over a slow disk: $(tail -5 "$work/log")"; gate_end "$rc"; }
grep -q '^message [0-9]*: zip: [0-9]* files' "$work/log" || fail "no table after Deliver > Zip of a whole track over a slow disk: $(tail -5 "$work/log")"
# newest first: what is above "preparing the zip..." came while the table was made (the project's opening is below it)
sed -n '/preparing the zip/q;p' "$work/log" | grep -qE "stopped( the window)? for ([4-9]|[1-9][0-9])" && { fail "the window stopped drawing while the whole track's table was made: $(grep stopped "$work/log")"; gate_stalls; }

# a card written by hand ("version = 0.1") gets the version too; a kit that no longer says which of the game's tracks it was made from gets no zip to share (every file would count as its own, the CD's whole)
mkdir "$work/ws2"
kit="$work/ws2/tracks/alps"
run2() { "$editor" --workspace "$work/ws2" --user "$work/u2" --cd "$repo/original" --port-data "$repo/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
run2 "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,$(typed 'Alps')" || fail "Clone for the refusals: $(tail -5 "$work/log")"
sed 's/^version=.*/version = 0.1/' "$kit/mod.ini" >"$work/card" && cp "$work/card" "$kit/mod.ini"
run2 'open-ws:1,0,patience:30,zip-ask,zip-write,zip-ask,zip-write,patience:10,ui-click:show_zip' || fail "Zip of a kit with a hand-written card: $(tail -5 "$work/log")"
grep -qx "version=0.1.1" "$kit/mod.ini" || fail "a hand-written card did not take the version: $(grep version "$kit/mod.ini")"
grep -q '^reveal: .*/build/alps-0\.1\.1\.zip$' "$work/log" || fail "no Show folder on the zip to share of the track after Zip: $(grep '^reveal' "$work/log")"
run2 'open-ws:1,0,patience:30,ui-click:deliver,patience:5,ui-tip:track_install' || fail "reopen of a built kit: $(tail -5 "$work/log")"
grep -q '^ui tip: track_install: none' "$work/log" || fail "a built whole track reopened: Install for testing is greyed: $(grep '^ui tip' "$work/log")"
# reopened, the zip to share of an earlier session is not this one's: no button that would show the local package instead
run2 'open-ws:1,0,patience:30,ui-rect:show_zip' && fail "a reopened kit offers Show folder: $(grep '^ui rect' "$work/log")"
grep -q 'no such widget drawn' "$work/log" || fail "the reopened kit's run failed for another reason: $(tail -5 "$work/log")"
rm "$kit/studio/origin.ini"
run2 'open-ws:1,0,patience:30,zip-ask' && fail "a kit that does not say what it was made from got a zip to share: $(tail -3 "$work/log")"
grep -q '^zip-ask: .*made from' "$work/log" || fail "the refusal does not say why: $(tail -3 "$work/log")"
[ ! -f "$kit/build/alps-0.1.2.zip" ] || fail "a zip to share was written without knowing the CD's files"

# New has no car yet: its car choice does nothing; Clone's road-only copy is the only kind of track
run "ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-rect:wizard_base" && fail "New offers a game car"
grep -q "ui-rect:wizard_base: no such widget drawn" "$work/log" || fail "New car: the run did not end at the missing base: $(tail -3 "$work/log")"

# a slow disk (the car takes 4 s more): the window goes on drawing while it is made, then while it is opened, and says so
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:origin_clone,patience:10,ui-click:wizard_name,patience:5,ui-text:Slow one,patience:5,ui-click:wizard_create,ui-hover:opening_project,0.5,patience:30,title,print-messages" || fail "Clone over a slow disk: $(tail -5 "$work/log")"
grep -q '^title: .*slow-one' "$work/log" || fail "the car cloned over a slow disk is not open: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && { fail "the window stopped drawing while the car was cloned"; gate_stalls; }

exit $failures
