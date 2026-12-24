#!/bin/sh
# Studio with no project given starts at its main menu (2026-11-30), whatever was open last; what was open is still under Recent, and a project given on the command line
# opens as before. Headless, with a settings folder of the test's own (TNFS_STUDIO_PREFS: where recent.txt is).
# usage: editor_start_menu.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
mkdir "$work/prefs"

# a project opened by name: it opens, and is remembered
"$editor" "$work/proj" --frames 4 --save --steps title >"$work/log" 2>&1 || fail "open a project: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" || fail "the project given did not open: $(cat "$work/log")"
grep -q "proj" "$work/prefs/recent.txt" || fail "the project is not in the recent list: $(cat "$work/prefs/recent.txt" 2>&1)"
# a track's check is live: what it shows is recorded when the track is opened or saved, so the Library can call it Valid
grep -q "^problems=[0-9]" "$work/proj/studio/check.ini" || fail "the track's problem count is not recorded for the Library: $(cat "$work/proj/studio/check.ini" 2>&1)"
cp "$work/prefs/recent.txt" "$work/recent.before"

# the next start, with nothing given: the main menu, not that project; the recent list as it was
"$editor" --frames 4 --steps title,print-panels >"$work/log" 2>&1 || fail "the next start: $(cat "$work/log")"
grep -q "^title: " "$work/log" || fail "no title printed: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" && fail "the next start reopened the last project instead of the main menu: $(cat "$work/log")"
cmp -s "$work/prefs/recent.txt" "$work/recent.before" || fail "a start at the main menu changed the recent list: $(cat "$work/prefs/recent.txt")"

# the Library lists the workspace's projects with their kind, origin and state; a click on a row offers Open; a workspace with none says so
ws="$work/lib-ws"
mkdir "$ws" "$ws/cars" "$ws/tracks"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps new-track:9 >"$work/log" 2>&1 || fail "make a track for the Library: $(cat "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-rect:library_open >"$work/log" 2>&1 && fail "Open was drawn with no row chosen"
grep -q "ui-rect:library_open: no such widget drawn" "$work/log" || fail "no row chosen: the run did not end at the missing Open: $(tail -3 "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-rect:library_open >"$work/log" 2>&1 || fail "a chosen row has an Open (a headless run drops the open itself, as a->go is dropped): $(tail -3 "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_search,ui-rect:library_row_road-9 >"$work/log" 2>&1 || fail "the row is drawn with the search box empty: $(cat "$work/log")"
mkdir "$work/empty-ws"
"$editor" --user "$work/u-lib2" --workspace "$work/empty-ws" --frames 6 --steps ui-rect:origin_new,ui-rect:library_row_road-9 >"$work/log" 2>&1 && fail "a row was drawn in an empty workspace"
grep -q "ui-rect:library_row_road-9: no such widget drawn" "$work/log" || fail "the empty workspace's run did not end at the missing row: $(tail -3 "$work/log")"

# the last opened is first: with two tracks, opening the second by name puts its card before road-9's (above, or left of it in the same line of cards)
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps new-track:14 >"$work/log" 2>&1 || fail "a second track: $(cat "$work/log")"
second=$(ls "$ws/tracks" | grep -v '^road-9$')
"$editor" "$ws/tracks/$second" --user "$work/u-lib" --workspace "$ws" --frames 4 --steps title >"$work/log" 2>&1 || fail "open the second track: $(cat "$work/log")"
top() { "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps "ui-rect:library_row_$1" 2>/dev/null | awk '/^ui rect: /{print $5 * 10000 + $4; exit}'; }
[ "$(top "$second")" -lt "$(top road-9)" ] || fail "the last opened is not first: $second at $(top "$second"), road-9 at $(top road-9)"

# Delete asks first; No keeps the project, Yes moves its folder to the trash (HOME is the test's own here)
mkdir -p "$work/home/.Trash"
unset XDG_DATA_HOME   # the Linux trash is under HOME then, so nothing here reaches the real one
HOME="$work/home" "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-click:library_delete,patience:10,ui-click:library_delete_no,patience:10,ui-rect:library_row_road-9 >"$work/log" 2>&1 || fail "Delete then Cancel: $(tail -3 "$work/log")"
[ -d "$ws/tracks/road-9" ] || fail "Cancel deleted the project"
# a move the trash refuses (here: a home whose trash is a file) leaves the project in the table and in Recent
"$editor" "$ws/tracks/road-9" --user "$work/u-lib" --workspace "$ws" --frames 4 --steps title >"$work/log" 2>&1 || fail "open road-9: $(cat "$work/log")"
mkdir "$work/nohome"
: >"$work/nohome/.Trash"
: >"$work/nohome/.local"
HOME="$work/nohome" "$editor" --user "$work/u-lib" --workspace "$(cd "$ws" && pwd -P)" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-click:library_delete,patience:10,ui-click:library_delete_yes,patience:10,ui-rect:library_row_road-9 >"$work/log" 2>&1 || fail "a refused Delete took the row away: $(tail -3 "$work/log")"
[ -d "$ws/tracks/road-9" ] || fail "a refused Delete lost the folder"
grep -q "tracks/road-9" "$work/prefs/recent.txt" || fail "a refused Delete took the project off Recent: $(cat "$work/prefs/recent.txt")"
# deleted through a workspace reached by a symlink: Recent keeps real paths, and the entry still goes
ln -s "$ws" "$work/ws-link"
HOME="$work/home" "$editor" --user "$work/u-lib" --workspace "$work/ws-link" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-click:library_delete,patience:10,ui-click:library_delete_yes,patience:10,ui-rect:library_row_road-9 >"$work/log" 2>&1 && fail "the deleted project is still in the table"
grep -q "ui-rect:library_row_road-9: no such widget drawn" "$work/log" || fail "the run after Delete did not end at the missing row: $(tail -3 "$work/log")"
[ -d "$ws/tracks/road-9" ] && fail "Delete left the folder in the workspace"
[ -n "$(find "$work/home" -path '*Trash*' -name project.ini)" ] || fail "the deleted project is not in the trash"
grep -q "tracks/road-9" "$work/prefs/recent.txt" && fail "the deleted project is still in Recent: $(cat "$work/prefs/recent.txt")"

# a Retouch row's edits are in its car or track project, which stays: the question says so, and only for a Retouch
mkdir -p "$ws/tweaks/retouched"
printf 'name=Retouched\n' >"$ws/tweaks/retouched/mod.ini"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_retouched,patience:10,ui-click:library_delete,patience:10,ui-rect:library_delete_note >"$work/log" 2>&1 || fail "no word on what a Retouch's Delete leaves: $(tail -3 "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps "ui-click:library_row_$second,patience:10,ui-click:library_delete,patience:10,ui-rect:library_delete_note" >"$work/log" 2>&1 && fail "a New project's Delete speaks of a Retouch"
grep -q "ui-rect:library_delete_note: no such widget drawn" "$work/log" || fail "the New project's run did not end at the missing note: $(tail -3 "$work/log")"

# New... and Clone... open the one wizard: New an empty track, Clone a car or a track and what it copies; a Create with no name is refused and the window stays; Cancel closes it
wiz() { "$editor" --user "$work/u-wiz" --workspace "$work/empty-ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
wiz ui-click:origin_new,patience:30,ui-rect:wizard_create || fail "New... opened no wizard: $(tail -3 "$work/log")"
wiz ui-click:origin_clone,patience:30,ui-rect:wizard_base || fail "Clone... opened no wizard: $(tail -3 "$work/log")"
wiz ui-click:origin_new,ui-click:wizard_track,ui-click:wizard_create,patience:10,ui-rect:wizard_create || fail "a track with no name: the wizard did not stay: $(tail -3 "$work/log")"
wiz ui-click:origin_new,ui-click:wizard_cancel,patience:10,ui-rect:wizard_create && fail "Cancel left the wizard up"
grep -q "ui-rect:wizard_create: no such widget drawn" "$work/log" || fail "Cancel: the run did not end at the missing Create: $(tail -3 "$work/log")"
[ -z "$(ls "$work/empty-ws/cars" "$work/empty-ws/tracks" 2>/dev/null | grep -v ':$')" ] || fail "the wizard made a project with no Create that could: $(ls -R "$work/empty-ws")"

# with no workspace the two windows that need one offer to choose it (the menu bar is behind them)
TNFS_STUDIO_PREFS="$work/prefs-nows" "$editor" --user "$work/u-nows" --frames 6 --steps ui-click:origin_new,patience:10,ui-rect:wizard_workspace >"$work/log" 2>&1 || fail "New project with no workspace offers none: $(tail -3 "$work/log")"
TNFS_STUDIO_PREFS="$work/prefs-nows" "$editor" --user "$work/u-nows" --frames 6 --steps ui-click:door_tweak,patience:10,ui-rect:tweak_workspace >"$work/log" 2>&1 || fail "Retouch with no workspace offers none: $(tail -3 "$work/log")"

# a car with a card picture shows it in its row; a project with none, or with a file that is no picture, is a row without one
thumbs="$work/thumb-ws"
mkdir -p "$thumbs/cars/painted" "$thumbs/cars/plain" "$thumbs/cars/broken"
for car in painted plain broken; do printf 'name=%s\n' "$car" >"$thumbs/cars/$car/mod.ini"; done
python3 -I - "$thumbs/cars/painted/card.png" <<'PY'
import struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
w, h = 309, 166
rows = b"".join(b"\0" + bytes((200, 40, 40, 255)) * w for _ in range(h))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
PY
printf 'not a picture\n' >"$thumbs/cars/broken/card.png"
thumb() { "$editor" --user "$work/u-thumb" --workspace "$thumbs" --frames 6 --steps "ui-rect:$1" >"$work/log" 2>&1; }
thumb library_thumb_painted || fail "no picture in the row of a car with a card: $(tail -3 "$work/log")"
for car in plain broken; do
    thumb "library_row_$car" || fail "$car: no row: $(tail -3 "$work/log")"
    thumb "library_thumb_$car" && fail "$car: a picture in its row"
    grep -q "ui-rect:library_thumb_$car: no such widget drawn" "$work/log" || fail "$car: the run did not end at the missing picture: $(tail -3 "$work/log")"
done

# an imported track's picture is the one its importer left in piece/, in its own shape (208 x 127, not stretched to the card's 309 x 166)
mkdir -p "$thumbs/tracks/imported/piece"
printf 'id=imported\nname=Imported\ntype=track\n' >"$thumbs/tracks/imported/project.ini"
python3 -I - "$thumbs/tracks/imported/piece/card.png" <<'PY'
import struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
w, h = 208, 127
rows = b"".join(b"\0" + bytes((40, 160, 40, 255)) * w for _ in range(h))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
PY
shape() { awk -v t="$1" '/^ui rect:/ { w = $(NF-1); h = $NF; d = w / h - t; if (d < 0) d = -d; ok = d < 0.05 } END { exit !ok }' "$work/log"; }
thumb library_thumb_imported || fail "no picture in the row of an imported track: $(tail -3 "$work/log")"
shape 1.638 || fail "the imported track's picture is stretched: $(grep '^ui rect' "$work/log")"
thumb library_thumb_painted || fail "the car's card: $(tail -3 "$work/log")"
shape 1.861 || fail "the car's card lost its shape: $(grep '^ui rect' "$work/log")"

# Duplicate copies a track or a car kit beside itself and the copy has its row; a Retouch has no Duplicate; what cannot be copied says why
dup() { "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
dup "ui-click:library_row_$second,patience:10,ui-click:library_duplicate,patience:10,ui-rect:library_row_$second-copy" || fail "Duplicate of a track made no row: $(tail -3 "$work/log")"
grep -q "^id=$second-copy" "$ws/tracks/$second-copy/project.ini" || fail "the copy does not carry its own id: $(cat "$ws/tracks/$second-copy/project.ini" 2>&1)"
mkdir -p "$ws/cars/kitcar/model" "$ws/cars/piececar/SIMDATA"
printf 'id=kitcar\nname=Kit car\ntype=car\nstem=KITCAR\n' >"$ws/cars/kitcar/mod.ini"
printf 'id=piececar\nname=Piece car\ntype=car\nstem=PIECE\n' >"$ws/cars/piececar/mod.ini"
dup "ui-click:library_row_kitcar,patience:10,ui-click:library_duplicate,patience:10,ui-rect:library_row_kitcar-copy" || fail "Duplicate of a car made no row: $(tail -3 "$work/log")"
grep -q "^stem=KITCARCO" "$ws/cars/kitcar-copy/mod.ini" || fail "the copy has no stem of its own: $(cat "$ws/cars/kitcar-copy/mod.ini" 2>&1)"
dup "ui-click:library_row_piececar,patience:10,ui-click:library_duplicate,patience:10,ui-rect:library_duplicate_why" || fail "a car that cannot be copied says nothing: $(tail -3 "$work/log")"
[ -e "$ws/cars/piececar-copy" ] && fail "a refused Duplicate left a folder"
dup "ui-click:library_row_retouched,patience:10,ui-rect:library_duplicate" && fail "a Retouch offers Duplicate"
grep -q "ui-rect:library_duplicate: no such widget drawn" "$work/log" || fail "the Retouch's run did not end at the missing Duplicate: $(tail -3 "$work/log")"

exit $failures
