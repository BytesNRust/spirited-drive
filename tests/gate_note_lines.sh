#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tests/gate_note.sh: what a failed game or editor run says in the public CI log (tools/ci_gate_notes.sh): the step, its status and time, what was waited for, the last mark
# and line of the log and a sanitizer's summary, with no folder of a path.
set -eu
src=${1:?source dir}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
. "$src/tests/gate_note.sh"
{
    echo 'input script: step 3: waiting for mark:screen=central'
    echo 'input script: step 3: mark:screen=central came'
    echo 'mark:trace=30'
    echo 'input script: step 4: waiting for mark:trace=600'
    echo '==77==ERROR: AddressSanitizer: heap-use-after-free on address 0x60200000'
    echo 'SUMMARY: AddressSanitizer: heap-use-after-free /srv/someone/work/game/race/replay.c:12:3 in play'
    echo 'saved /srv/runner/work/x/x/original/SIMDATA/Replay.rpl'
    echo ''
} > "$work/game.log"
gate_start
gate_t0=$((gate_t0 - 40))   # as if the run took 40 s
note=$(gate_note some_test "the replay did not play: $work/x.rpl: tail" 124 "$work/game.log")
# as the Gate prints it
mkdir -p "$work/b/Testing/Temporary"
printf '%s\n' "$note" > "$work/b/Testing/Temporary/LastTest.log"
public=$(sh "$src/tools/ci_gate_notes.sh" "$work/b")
has() { case $public in *"$1"*) ;; *) fail "no «$1» in: $public" ;; esac; }
has 'some_test: the replay did not play'
has 'status 124 (timed out)'
case $public in *'after 40 s'*|*'after 41 s'*) ;; *) fail "not the time it took: $public" ;; esac
has 'waiting for mark:trace=600'
has 'last mark trace=30'
has 'last line saved Replay.rpl'
has 'sanitizer AddressSanitizer: heap-use-after-free replay.c:12:3 in play'
case $public in *someone*|*/srv/*|*"$work"*) fail "a path in: $public" ;; esac
# a run that left no log still says its step and status
public=$(gate_note some_test "did not race" 1 "$work/none.log")
case $public in *'did not race, status 1 after'*'no log'*) ;; *) fail "no log: $public" ;; esac
# nor does the step's name, which may hold a file
public=$(gate_note some_test "the replay of $work/run/x.rpl did not end by itself" 3 "$work/game.log")
case $public in *"$work"*|*/run/*) fail "a path in the step: $public" ;; esac
case $public in *'the replay of x.rpl did not end by itself, status 3'*) ;; *) fail "the step: $public" ;; esac
[ "$failures" = 0 ] || exit 1
echo ok
