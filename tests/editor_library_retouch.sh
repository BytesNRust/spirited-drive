#!/bin/sh
# The Library on screen with a Retouch (owner 2026-12-13): one row for the tweak and its working copy; once the tweak is deleted the copy shows as a row of its own, and
# deleting that one says nothing about edits that stay elsewhere. Headless, with a workspace and settings of the test's own.
# Then the pictures of a retouched original, which has no card.png: a track's is its road from above and a car's its Control Central photo, both made from the game's files and never written in the
# project. The car's needs the CD in REPO/original and is left out without it.
# usage: editor_library_retouch.sh EDITOR REPO MAKE_FAKE_TRI
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
make_tri=$3

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws/cars/f512tr/studio" "$ws/tweaks/f512tr-tweak" "$ws/cars/f512tr.piece/SIMDATA"
printf 'name=Copy\n' >"$ws/cars/f512tr/mod.ini"
printf 'origin=retouch\nbase=F512TR\n' >"$ws/cars/f512tr/studio/origin.ini"
printf 'name=Retouched\n' >"$ws/tweaks/f512tr-tweak/mod.ini"
printf 'name=Left\n' >"$ws/cars/f512tr.piece/mod.ini"

lib() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
absent() { lib "$1" && return 1; grep -q "no such widget drawn" "$work/log"; }

lib ui-rect:library_row_f512tr-tweak || fail "the Retouch has no row: $(tail -3 "$work/log")"
absent ui-rect:library_row_f512tr || fail "the working copy is a row of its own: $(tail -3 "$work/log")"
absent ui-rect:library_row_f512tr.piece || fail "a passing folder is listed: $(tail -3 "$work/log")"

rm -r "${work:?}/ws/tweaks/f512tr-tweak"
lib ui-click:library_row_f512tr,patience:10,ui-rect:library_open || fail "the copy without its tweak is not listed: $(tail -3 "$work/log")"
lib ui-click:library_row_f512tr,patience:10,ui-click:library_delete,patience:10,ui-rect:library_delete_yes || fail "the copy cannot be deleted: $(tail -3 "$work/log")"
absent ui-click:library_row_f512tr,patience:10,ui-click:library_delete,patience:10,ui-rect:library_delete_note || fail "the copy's Delete speaks of edits that stay: $(tail -3 "$work/log")"

# a retouched original track (its tweak and working copy) shows its road from above; a car shows the CD's photo of it
tws="$work/pics"
cd_dir="$work/cd"
mkdir -p "$tws/tracks/TR1" "$tws/tweaks/tr1-tweak/track_light" "$tws/cars/f512tr/studio" "$tws/tweaks/f512tr-tweak" "$cd_dir/SIMDATA/MISC"
printf 'kind=original-track\nstem=TR1\n' >"$tws/tracks/TR1/original.ini"
printf 'name=Road\n' >"$tws/tweaks/tr1-tweak/mod.ini"
printf 'name=Copy\n' >"$tws/cars/f512tr/mod.ini"
printf 'origin=retouch\nbase=F512TR\n' >"$tws/cars/f512tr/studio/origin.ini"
printf 'name=Retouched\n' >"$tws/tweaks/f512tr-tweak/mod.ini"
"$make_tri" "$cd_dir/SIMDATA/MISC/TR1.TRI" 40 || fail "no synthetic TRI"
pic() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$tws" --cd "$1" --frames 20 --steps "ui-rect:library_thumb_$2" >"$work/log" 2>&1; }
pic "$cd_dir" tr1-tweak || fail "the retouched track has no picture: $(tail -3 "$work/log")"
if [ -f "$repo/original/FRONTEND/ART/CONTROL/CENTRAL.QFS" ]; then
    pic "$repo/original" f512tr-tweak || fail "the retouched car has no picture: $(tail -3 "$work/log")"
fi
[ -z "$(find "$tws" -name '*.png')" ] || fail "a picture was written in a project: $(find "$tws" -name '*.png')"

[ "$failures" = 0 ] && echo "editor_library_retouch: ok"
