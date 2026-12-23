#!/bin/sh
# The start screen's layout (design 2026-12-22): the four doors in a left column, the last opened project to go on with, the projects as cards with a button for the list,
# and the chosen project's buttons kept.
# usage: editor_main_screen.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws/cars/fresh" "$ws/cars/other"
printf 'name=Fresh\n' >"$ws/cars/fresh/mod.ini"
printf 'name=Other\n' >"$ws/cars/other/mod.ini"

lib() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
rect() { grep "^ui rect: $1 " "$work/log" | head -1; }
# the x, y, width and height of the widget printed
x() { rect "$1" | awk '{print $4}'; }
y() { rect "$1" | awk '{print $5}'; }
w() { rect "$1" | awk '{print $6}'; }
h() { rect "$1" | awk '{print $7}'; }

lib "ui-rect:library_row_fresh,ui-rect:library_row_other,ui-rect:origin_new,ui-rect:origin_import,ui-rect:library_view_list" || fail "the screen: $(tail -3 "$work/log")"
[ "$(h library_row_fresh)" -gt 100 ] || fail "the projects are not cards: $(rect library_row_fresh)"
[ "$(y library_row_fresh)" = "$(y library_row_other)" ] || fail "two cards are not side by side: $(rect library_row_fresh) / $(rect library_row_other)"
[ "$(x origin_new)" = "$(x origin_import)" ] && [ "$(y origin_import)" -gt "$(y origin_new)" ] || fail "the doors are not a column: $(rect origin_new) / $(rect origin_import)"
[ "$(x library_row_fresh)" -gt "$(( $(x origin_new) + $(w origin_new) ))" ] || fail "the projects are not right of the doors"

# the list: one under the other, as rows
lib "ui-click:library_view_list,ui-rect:library_row_fresh,ui-rect:library_row_other" || fail "the list: $(tail -3 "$work/log")"
[ "$(h library_row_fresh)" -lt 60 ] && [ "$(y library_row_fresh)" != "$(y library_row_other)" ] || fail "the list is not rows: $(rect library_row_fresh) / $(rect library_row_other)"

# a card chosen has the project's buttons
lib "ui-click:library_row_fresh,ui-rect:library_open,ui-rect:library_duplicate,ui-rect:library_delete,ui-rect:library_detail" || fail "a chosen card: $(tail -3 "$work/log")"

# the two faces the Manager has: Atkinson Hyperlegible to read, Copperplate for the name on the start screen
lib "print-font" || fail "print-font: $(tail -3 "$work/log")"
grep -q "^font: body Atkinson Hyperlegible" "$work/log" || fail "the start screen is not in Atkinson: $(grep '^font' "$work/log")"

# what was opened last is offered first, above the rest
"$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps new-track:9 >"$work/log" 2>&1 || fail "make a track: $(tail -3 "$work/log")"
"$editor" "$ws/tracks/road-9" --user "$work/u" --workspace "$ws" --frames 4 --steps title >"$work/log" 2>&1 || fail "open the track: $(tail -3 "$work/log")"
lib "ui-rect:library_continue,ui-rect:library_row_fresh" || fail "continue: $(tail -3 "$work/log")"
[ "$(y library_continue)" -lt "$(y library_row_fresh)" ] || fail "Continue is not above the cards"
[ "$failures" = 0 ]
