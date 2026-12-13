#!/bin/sh
# The empty car is Studio's own: New > Car works with a game data folder that has none (a release's, an older checkout's), from the app bundle
# (Contents/Resources/empty_car) as from a build tree; a Studio without it says so and leaves no car.
# usage: editor_empty_car_shipped.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
ws="$work/ws"
app="$work/Spirited Drive Studio.app"
mkdir -p "$ws" "$work/nocd" "$work/release-data" "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$editor" "$app/Contents/MacOS/tnfs-track-editor"
run() { "$app/Contents/MacOS/tnfs-track-editor" --workspace "$ws" --user "$work/u" --cd "$work/nocd" --port-data "$work/release-data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
new() { echo "ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-click:wizard_name,patience:5,ui-text:$1,patience:5,ui-click:wizard_create,patience:30,status,title"; }

# 1. a Studio with no empty car beside it: refused and said
run "$(new 'No box')"
[ -e "$ws/cars/no-box" ] && fail "a Studio with no empty car made one from somewhere else"
grep -q "empty car is not found" "$work/log" || fail "no word about the missing empty car: $(tail -3 "$work/log")"

# 2. the build tree's copy, shipped in the bundle
[ -f "$(dirname "$editor")/empty_car/mod.ini" ] || fail "the build has no empty_car beside the editor"
cp -R "$(dirname "$editor")/empty_car" "$app/Contents/Resources/empty_car"
run "$(new 'My box')" || fail "New car: $(tail -3 "$work/log")"
grep -qx 'name=My box' "$ws/cars/my-box/mod.ini" 2>/dev/null || fail "no kit of the new car: $(tail -3 "$work/log")"

[ "$failures" = 0 ] && echo "editor_empty_car_shipped: ok"
