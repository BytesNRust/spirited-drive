#!/bin/sh
# Studio's own log (logs/studio.log in Studio's settings folder), in the user's flows, headless: a project opened, saved and built, a Drive that is refused (the reason is in the
# log), the run before kept, the home folder written "~", a run with no settings folder of its own writing nothing, and Open the log folder.
# usage: editor_log_flow.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export HOME="$work"
unset TNFS_LOG_RAW   # the log as a player gets it: the home folder written "~"
prefs="$work/prefs"
mkdir -p "$prefs" "$work/data/track_light"
printf '#!/bin/sh\nexit 0\n' > "$work/tnfs-there"
chmod +x "$work/tnfs-there"
log="$prefs/logs/studio.log"
has() { grep -Fq "$1" "$log" || fail "the log does not say '$1': $(cat "$log" 2>/dev/null)"; }
studio() { TNFS_STUDIO_PREFS="$prefs" "$editor" "$@" >"$work/log" 2>&1; }

studio "$work/proj" --game "$work/tnfs-there" --frames 4 --steps edit,save,poll-wait:1,build,poll-wait:1 || fail "open, save, build: $(cat "$work/log")"
[ -f "$log" ] || { fail "no log in Studio's settings folder"; exit $failures; }
has "Spirited Drive Studio "
has "started: "
has "system: "
has "game: ~/tnfs-there (found)"
has "workspace: "
has "action: open ~/proj"
has "result: open: done"
has "action: save"
has "result: save: done: saved"
has "action: build"
has "result: build: done"
has "message: saved"
has "exit: clean"
grep -Fq "$work/proj" "$log" && fail "the log names the home folder: $(cat "$log")"

# a Drive with no game: refused, and the log says why
studio "$work/proj" --game "$work/no-game" --frames 4 --steps drive-open,drive-start,poll-wait:1
has "game: ~/no-game (not found)"
has "action: drive"
has "result: drive: refused: "
[ "$(ls "$prefs/logs" | grep -c '^studio-[0-9]*-[0-9]*.*\.log$')" -ge 1 ] || fail "the run before is not kept: $(ls "$prefs/logs")"

# Open the log folder: the Log panel's button shows the folder of the log
studio "$work/proj" --game "$work/tnfs-there" --window 1280x800 --frames 4 --steps ui-focus:Log,patience:5,ui-click:open_log_folder,poll-wait:2 || fail "Open the log folder: $(cat "$work/log")"
grep -q "^reveal: .*prefs/logs" "$work/log" || fail "the button did not show the log folder: $(cat "$work/log")"

# a run with no settings folder of its own (a test, a script) writes no log in the player's folder
mkdir "$work/h2"
HOME="$work/h2" "$editor" "$work/proj" --game "$work/tnfs-there" --frames 2 >"$work/log" 2>&1 || fail "a headless run: $(cat "$work/log")"
[ -z "$(find "$work/h2" -name 'studio*.log')" ] || fail "a headless run wrote a log in the player's folder"

exit $failures
