#!/bin/sh
# The sky of a track made from scratch, in the window, headless: the Look step has the Sky tab, opening it changes nothing in the build, and an edited value
# goes into the piece's INFO beside a midday tint that changes nothing. usage: editor_own_sky.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

p="$work/p"
"$editor" "$p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
run() { "$editor" "$p" --user "$work/u" --window 1280x800 --frames 60 --steps "$1" >"$work/log" 2>&1; }
build() { rm -rf "$p/build"; "$editor" "$p" --user "$work/u" --frames 4 --build >"$work/log" 2>&1 || fail "build: $(cat "$work/log")"; cp "$p"/build/*.zip "$1" || fail "no zip"; }
info() { unzip -p "$1" "$(unzip -Z1 "$1" | grep -i 'INFO$' | head -1)" | tr '\n' ,; }
sky="ui-click:step_Look,patience:10,ui-focus:Sky,patience:5"

build "$work/before.zip"
[ ! -f "$p/stage1/info.txt" ] || fail "a build wrote the sky file"

run "$sky,ui-rect:kit_sky_brightness,ui-absent:kit_sky_stage" || fail "the Sky tab: $(tail -5 "$work/log")"
[ -f "$p/stage1/info.txt" ] || fail "the Sky tab made no info.txt"
build "$work/opened.zip"
cmp -s "$work/before.zip" "$work/opened.zip" || fail "looking at the sky changed the build"

run "$sky,ui-click:kit_sky_brightness,key:Cmd+A,ui-text:200,key:Tab,patience:5" || fail "Brightness: $(tail -5 "$work/log")"
build "$work/edited.zip"
info "$work/edited.zip" | grep -q ',256,256,256,0,200,' || fail "the INFO has no edited midday tint: $(info "$work/edited.zip")"

# Window > Sky (its 18th item) shows the tab on any step, not only on Look
"$editor" "$work/p2" --user "$work/u2" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
p="$work/p2"
run "ui-click:step_Edges and scenery,layout-settled:30,panel:17,patience:10,ui-rect:kit_sky_brightness" || fail "Window > Sky on another step: $(tail -5 "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
