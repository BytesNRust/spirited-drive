#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a game for a walk and writes in OUT when each line of its input script and each mark came (the log has no times), so that a walk that stands still in CI says
# since when and after what. Once LOG has been still for STILL seconds, on a Mac, OUT also gets the calls the game's main thread was in (`sample`, function names only).
# The game's output and status are its own. OUT's lines are for GATE-LOG notes (tests/tournament_auto.cmake).
# usage: walk_watch.sh LOG OUT STILL GAME [ARGUMENT...]
set -u
log=${1:?log} out=${2:?out} still=${3:?seconds}
shift 3
: > "$out"
began=$(date +%s)
"$@" &
game=$!
trap 'kill "$game" 2> /dev/null; exit 143' TERM INT HUP

# the main thread's heaviest calls, the innermost first
calls() {
    LC_ALL=C awk '
        /^Call graph:/ { on = 1; next }
        on && /^ +[0-9]+ Thread_/ { if (seen++) exit; next }
        on && seen { d = match($0, /[0-9]/); if (d == 0 || d <= depth + 0) exit; depth = d; sub(/^[^0-9]*[0-9]+ /, ""); sub(/  \(in .*/, ""); name[++n] = $0 }
        END { for (i = n; i > 0 && i > n - 12; i--) printf("%s%s", (i < n ? ", " : ""), name[i]); print "" }' "$1"
}

lines=0 quiet=$began sampled=0
while kill -0 "$game" 2> /dev/null; do
    now=$(date +%s)
    count=0
    [ ! -f "$log" ] || count=$(wc -l < "$log")
    if [ "$count" -ne "$lines" ]; then
        [ "$count" -gt "$lines" ] || lines=0
        tail -n "+$((lines + 1))" "$log" | head -n "$((count - lines))" | LC_ALL=C grep -a '^mark:\|^input script: \|^race: ' | sed "s/^/at $((now - began)) s /" >> "$out"
        lines=$count quiet=$now sampled=0
    elif [ "$sampled" -eq 0 ] && [ $((now - quiet)) -ge "$still" ]; then
        sampled=1   # once for each silence
        if command -v sample > /dev/null; then
            # a CI runner may not let a process look at another one without root
            sample "$game" 1 -file "$out.sample" > /dev/null 2>&1 || { [ -n "${CI:-}" ] && sudo -n sample "$game" 1 -file "$out.sample" > /dev/null 2>&1; }
            if [ -s "$out.sample" ]; then echo "still at $((now - began)) s in $(calls "$out.sample")" >> "$out"
            else echo "still at $((now - began)) s, no sample" >> "$out"; fi
        fi
    fi
    sleep 1
done
wait "$game"
