#!/bin/sh
# Studio's Settings window, Drive settings: the game settings the drives use are the installed game's until Studio has its own; they are copied from one of the installed game's modes, dropped
# again, or changed in the game itself, opened on Studio's folder (the installed game is only read).
# usage: editor_drive_settings.sh EDITOR ORIGINAL_DIR. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
orig=$2
[ -r "$orig/SIMDATA/CARFAMS/WAGON.CFM" ] || { echo "skip: no game files in $orig"; exit 77; }
player="$work/player" kept="$work/prefs/game-settings"
mkdir -p "$player" "$work/prefs" "$work/ws" || exit 1
printf 'render_scale=3\nhud_units=metric\n' >"$player/restomod.cfg"
printf 'hud_units=imperial\n' >"$player/stock.cfg"
printf 'installed' >"$player/config.dat"
printf '#!/bin/sh\necho "$@" >"%s/game-args"\nenv | grep "^TNFS_" >>"%s/game-args"\n' "$work" "$work" >"$work/fake-game" && chmod +x "$work/fake-game" || exit 1
studio() { TNFS_STUDIO_PREFS="$work/prefs" "$editor" --user "$player" --workspace "$work/ws" --cd "$orig" --game "$work/fake-game" --frames 2 --steps "$1" >"$work/log" 2>&1; }

studio settings-open,ui-click:settings_drive_stock || fail "Copy from Stock: $(cat "$work/log")"
grep -q '^hud_units=imperial' "$kept/restomod.cfg" 2>/dev/null || fail "Stock's options are not Studio's: $(ls "$kept" 2>&1; cat "$kept/restomod.cfg" 2>&1)"
[ -f "$kept/config.dat" ] || fail "the installed game's config.dat was not copied"

studio settings-open,ui-click:settings_drive_installed || fail "Use the installed game's: $(cat "$work/log")"
[ -f "$kept/restomod.cfg" ] || [ -f "$kept/config.dat" ] && fail "Studio still has settings of its own: $(ls "$kept")"

studio settings-open,ui-click:settings_drive_change,poll-wait:30 || fail "Change in the game: $(cat "$work/log")"
grep -q -- "--user $kept" "$work/game-args" 2>/dev/null || fail "the game was not opened on Studio's folder: $(cat "$work/game-args" "$work/log" 2>&1)"
grep -q -- "--drive" "$work/game-args" && fail "the game is not opened on its menus: $(cat "$work/game-args")"
grep -q '^TNFS_NO_SEND=1' "$work/game-args" || fail "a game opened by Studio must not send usage: $(cat "$work/game-args")"
grep -qx 'TNFS_OPEN_SETTINGS=1' "$work/game-args" || fail "the game is not asked to open its settings: $(cat "$work/game-args")"
grep -q '^hud_units=metric' "$kept/restomod.cfg" 2>/dev/null || fail "the game does not start from the installed game's settings: $(cat "$kept/restomod.cfg" 2>&1)"
grep -qx 'profile=restomod' "$kept/port.cfg" || fail "the game would not open in Restomod: $(cat "$kept/port.cfg" 2>&1)"
grep -qx 'fullscreen=0' "$kept/restomod.cfg" || fail "the settings game would cover Studio: $(cat "$kept/restomod.cfg")"
[ "$(cat "$player/restomod.cfg")" = "$(printf 'render_scale=3\nhud_units=metric')" ] || fail "the installed game's file was written"
# with the Settings window closed the game is still looked after: what it prints is taken, so it never blocks on it
printf '#!/bin/sh\nhead -c 400000 /dev/zero\n: >"%s/game-done"\n' "$work" >"$work/fake-game"
studio settings-open,ui-click:settings_drive_change,ui-click:settings_close,poll-wait:10 || fail "Change in the game, window closed: $(cat "$work/log")"
[ -f "$work/game-done" ] || fail "the game blocked on its own output once the Settings window was closed"
exit "$failures"
