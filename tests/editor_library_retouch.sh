#!/bin/sh
# The Library on screen with a Retouch (owner 2026-12-13): one row for the tweak and its working copy; once the tweak is deleted the copy shows as a row of its own, and
# deleting that one says nothing about edits that stay elsewhere. Headless, with a workspace and settings of the test's own.
# usage: editor_library_retouch.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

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

[ "$failures" = 0 ] && echo "editor_library_retouch: ok"
