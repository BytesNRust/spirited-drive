#!/bin/sh
# The status bar in the user's flows, headless: the start screen, a project opened, saved and built (the last message and the list of them), an install running beside the window
# (the busy words), a turn of the window that takes long (the stall, named, and kept in the list), and the Messages button.
# A step that follows another in the same frame reads the bar as drawn before it: poll-wait:1 between them.
# usage: editor_status_bar.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

# a game that is there. Its install lasts until $work/go is there (at most 30 s): the test makes it when the bar has said "Installing", so no slow frame can outlast the install
printf '#!/bin/sh\nuser=; zip=\nwhile [ $# -gt 0 ]; do case "$1" in --user) user=$2; shift;; --install) zip=$2; shift;; esac; shift; done\nn=0; while [ ! -e "%s" ] && [ "$n" -lt 300 ]; do sleep 0.1; n=$((n + 1)); done\nmkdir -p "$user/mods/$(basename "$zip" .zip)" && echo "installed $(basename "$zip" .zip) 0.1"\n' "$work/go" > "$work/slow-tnfs"
chmod +x "$work/slow-tnfs"
mkdir -p "$work/data/track_light"   # its data/ beside it: a released Studio has no source tree to fall back on and would say the folder is not found
game="$work/slow-tnfs"

# start screen: the bar is there with nothing to say
"$editor" --game "$game" --frames 4 --steps print-bar >"$work/log" 2>&1 || fail "start screen: $(cat "$work/log")"
grep -q "^bar: status= | busy= | slow=" "$work/log" || fail "the start screen's bar is not empty: $(cat "$work/log")"

# a project opened: its message in the bar; saved: the newer message in the bar, the older still in the list
"$editor" "$work/proj" --game "$game" --frames 4 --steps print-bar,edit,save,poll-wait:1,print-bar,print-messages >"$work/log" 2>&1 || fail "open, edit, save: $(cat "$work/log")"
grep -q "^bar: status=opened: " "$work/log" || fail "the bar does not say the project was opened: $(cat "$work/log")"
grep -q "^bar: status=saved" "$work/log" || fail "the bar does not say the project was saved: $(cat "$work/log")"
grep -q "^message 0: saved" "$work/log" && grep -q "^message [1-9]: opened: " "$work/log" || fail "the messages are not saved then opened: $(cat "$work/log")"

# an install runs beside the window: the bar says so while it does
( n=0; while ! grep -q '| busy=Installing |' "$work/log" 2> /dev/null && [ "$n" -lt 300 ]; do sleep 0.1; n=$((n + 1)); done; : > "$work/go" ) &
"$editor" "$work/proj" --frames 4 --build --game "$game" --user "$work/u" --steps print-bar,key:U,poll-wait:1,print-bar >"$work/log" 2>&1 || fail "install: $(cat "$work/log")"
wait
grep -q "| busy=Installing |" "$work/log" || fail "the bar does not say an install is running: $(cat "$work/log")"
[ "$(grep -c '| busy= |' "$work/log")" -ge 1 ] || fail "the bar was busy before the install: $(cat "$work/log")"

# a headless run's pictures do not depend on how fast the machine was: no stall is reported unless asked for (TNFS_STATUS_STALLS)
"$editor" "$work/proj" --game "$game" --frames 4 --steps poll-wait:1,print-bar --shot "$work/quick.png" >"$work/log" 2>&1 || fail "a quick run: $(cat "$work/log")"
"$editor" "$work/proj" --game "$game" --frames 4 --steps stall:700,poll-wait:1,print-bar,print-messages --shot "$work/slow.png" >"$work/log" 2>&1 || fail "a slow run: $(cat "$work/log")"
grep -q "stopped.*for [0-9.]* s" "$work/log" && fail "a headless run reported a stall nobody asked about: $(cat "$work/log")"
cmp -s "$work/quick.png" "$work/slow.png" || fail "a slow run drew another window than a quick one"

# the window stops answering for a while: named in the bar and kept in the messages
TNFS_STATUS_STALLS=1 "$editor" "$work/proj" --game "$game" --frames 4 --steps stall:700,poll-wait:1,print-bar,print-messages >"$work/log" 2>&1 || fail "a stall: $(cat "$work/log")"
grep -Eq "^bar: .*\| slow=.*stopped.*for [0-9.]+ s" "$work/log" || fail "the bar does not say the window stopped: $(cat "$work/log")"
grep -Eq "^message [0-9]+: .*stopped.*for [0-9.]+ s" "$work/log" || fail "the stall is not in the messages: $(cat "$work/log")"

# the Messages button opens the list (the picture is for a person; the click must find the button)
"$editor" "$work/proj" --game "$game" --window 960x1200 --frames 4 --steps ui-click:status_messages,ui-rect:status_message0 --shot "$work/messages.png" >"$work/log" 2>&1 || fail "the Messages button: $(cat "$work/log")"
[ -s "$work/messages.png" ] || fail "no picture of the messages list"

exit $failures
