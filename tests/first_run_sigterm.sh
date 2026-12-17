#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: first_run_sigterm.sh <tnfs binary>
# SIGTERM (kill, logout, a system shutdown) ends the game while the first start's box or its file chooser is open: nothing reads SDL's quit event there.
# TNFS_FIRST_RUN_BOX (development builds) stands in for both: "wait" a box that stays open, "pick-wait" a chooser that never answers.
set -u
. "$(dirname "$0")/../tools/pids.sh"
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_first_sigterm.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; echo "GATE-LOG: first_run_sigterm: $*"; failures=$((failures + 1)); }
for box in wait pick-wait; do
    mkdir -p "$work/$box/user" "$work/$box/pref" "$work/$box/mods"
    # run from the empty folder: a development build takes ./original otherwise
    (cd "$work/$box" && exec env TNFS_PREF_DIR="$work/$box/pref" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_NO_SEND=1 TNFS_VERBOSE=1 \
        TNFS_FIRST_RUN_BOX="$box" "$bin" --mods "$work/$box/mods" --user "$work/$box/user" > "$work/$box/log" 2>&1) &
    pid=$!
    n=0
    while kill -0 "$pid" 2> /dev/null && ! grep -aq 'start box seen' "$work/$box/log" 2> /dev/null && [ "$n" -lt 60 ]; do sleep 1; n=$((n + 1)); done
    grep -aq 'start box seen' "$work/$box/log" || fail "$box: the start box was not reached"
    sleep 1
    kill -0 "$pid" 2> /dev/null || fail "$box: the game ended before the signal"
    pids_signal TERM "$pid"
    n=0
    while kill -0 "$pid" 2> /dev/null && [ "$n" -lt 10 ]; do sleep 1; n=$((n + 1)); done
    if kill -0 "$pid" 2> /dev/null; then
        fail "$box: the game was still running 10 s after SIGTERM"
        pids_signal KILL "$pid"
    fi
    wait "$pid" 2> /dev/null
    rc=$?
    [ "$rc" -eq 0 ] || fail "$box: the game ended with $rc, not 0"
done
[ "$failures" -eq 0 ] || exit 1
echo "ok"
