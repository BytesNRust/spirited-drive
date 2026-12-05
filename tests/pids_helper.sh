#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/pids.sh stops the processes a script started by their ids: the children of an id, everything under a noted id, and never a process
# of the same command that something else started (the decoy: the same "sleep N" as the one started here).
# usage: tests/pids_helper.sh      Exit 0 = pass.
set -u
. "$(dirname "$0")/../tools/pids.sh"
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_pids.XXXXXX")
cleanup() {
    pids_stop "$work/noted" KILL
    kill "${decoy:-0}" 2> /dev/null
    rm -rf "${work:?}"
}
trap cleanup EXIT

alive() { kill -0 "$1" 2> /dev/null; }
# waits (10 s at most) until the command succeeds
until_ok() { n=0; while ! "$@" 2> /dev/null && [ "$n" -lt 100 ]; do sleep 0.1; n=$((n + 1)); done; "$@" 2> /dev/null; }
has_children() { [ -n "$(pids_children "$1")" ]; }
has_descendants() { [ "$(pids_descendants "$1" | wc -l)" -ge "$2" ]; }
gone() { ! alive "$1"; }

sleep 120 &   # the decoy: the same command line as what is started below
decoy=$!

# 1. the children of an id are found, and only those signalled
sh -c 'sleep 120 & wait' &
a=$!
until_ok has_children "$a" || fail "the child of the first process is not listed"
child=$(pids_children "$a" | head -n 1)
[ -n "$child" ] && [ "$child" != "$a" ] || fail "pids_children gave '$child'"
pids_signal_children TERM "$a"
until_ok gone "$child" || fail "the child was not stopped by pids_signal_children"
wait "$a" 2> /dev/null
alive "$decoy" || fail "the decoy (the same command, started elsewhere) was stopped"

# 2. everything under a noted id (two levels, two children) is stopped, the decoy is not
sh -c 'sh -c "sleep 120 & wait" & sleep 120 & wait' &
b=$!
pids_note "$work/noted" "$b"
until_ok has_descendants "$b" 3 || fail "the second process's tree did not show: $(pids_descendants "$b" | wc -l) of 3"
tree=$(pids_descendants "$b")
pids_stop "$work/noted"
for p in $tree "$b"; do until_ok gone "$p" || fail "$p of the noted tree was not stopped"; done
wait "$b" 2> /dev/null
alive "$decoy" || fail "the decoy was stopped by pids_stop"

# 3. an empty, a non-numeric and a system id are never signalled (kill 0 would hit this very script's group)
pids_signal TERM "" abc 0 1 -1 "1 2"
pids_signal_children TERM "" abc
alive "$decoy" || fail "the decoy died of a bad id"
# a pid file that is not there (the way link_loopback reads one) gives an empty id: nothing is signalled, not the group
pids_signal TERM "$(cat "$work/no_such_pid" 2> /dev/null)"
alive "$decoy" || fail "the decoy died of a missing pid file"
pids_stop "$work/none" || fail "pids_stop of a missing file failed"

# 4. pids_show names a live id and skips a dead one
pids_show "$decoy" | grep -q "sleep 120" || fail "pids_show did not name the decoy: $(pids_show "$decoy")"
[ -z "$(pids_show "$b")" ] || fail "pids_show listed a stopped process"

# 5. the Windows table: the text of MSYS2's "ps -W" (a header, then PID PPID PGID WINPID TTY UID STIME COMMAND) gives "pid ppid" a line, header and odd lines skipped
canned='      PID    PPID    PGID     WINPID   TTY         UID    STIME COMMAND
     4012    3990    4012       5120  cons0    197609 12:01:02 /usr/bin/timeout
     4013    4012    4012       6044  cons0    197609 12:01:02 /d/a/build/tnfs.exe
        0       0       0          0  ?             0 11:59:00 System
 garbage'
want='4012 3990
4013 4012
0 0'
[ "$(pids_table_windows "$canned")" = "$want" ] || fail "the Windows table is '$(pids_table_windows "$canned")'"
[ "$(pids_table_windows "" | wc -l | tr -d ' ')" = 0 ] || fail "an empty ps -W text gave lines"

[ "$failures" -eq 0 ] || exit 1
echo "pids helper: ok"
