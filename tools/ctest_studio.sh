#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a CI ctest command with the Studio's tests (label studio, CMakeLists.txt) apart. STUDIO_WARN=true (a Candidate, or a run by hand that asks for it): the command runs
# without them, then on them alone; a red one of the Studio's only warns, because the downloads never contain Studio. Anything else (a pull request): the command runs as given.
# The failed-test log left behind is the first run's, so the caller's retry (tools/ctest_retry_once.sh) and notes read the tests that block.
# A caller's -I selection counts among the tests left after -LE, so a shard's numbers move with the filter; all shards together still run every test.
# usage: ctest_studio.sh CTEST_COMMAND... --test-dir DIR ... -LE '^signal$' ...
set -u
[ "${STUDIO_WARN:-}" = true ] || exec "$@"

n=$# build="" prev="" signal=0
while [ "$n" -gt 0 ]; do
    a=$1
    shift
    [ "$prev" != --test-dir ] || build=$a
    if [ "$prev" = -LE ] && [ "$a" = '^signal$' ]; then
        signal=1
        set -- "$@" '^(signal|studio)$'
    else
        set -- "$@" "$a"
    fi
    prev=$a
    n=$((n - 1))
done
[ -n "$build" ] || { echo "ctest_studio: the command needs --test-dir" >&2; exit 2; }
[ "$signal" -eq 1 ] || set -- "$@" -LE '^studio$'

"$@"
game=$?

tmp=$build/Testing/Temporary
kept=$(mktemp -d) || exit 2
trap 'rm -rf "${kept:?}"' EXIT
for f in LastTest.log LastTestsFailed.log; do
    [ ! -f "$tmp/$f" ] || cp "$tmp/$f" "$kept/$f"
done

# the same command for the Studio's alone: the game's filter back to the signal one, or the one added taken off
n=$#
[ "$signal" -eq 1 ] || n=$((n - 2))
prev="" i=$#
while [ "$i" -gt 0 ]; do
    a=$1
    shift
    if [ "$n" -gt 0 ]; then
        if [ "$prev" = -LE ] && [ "$a" = '^(signal|studio)$' ]; then
            set -- "$@" '^signal$'
        else
            set -- "$@" "$a"
        fi
        n=$((n - 1))
    fi
    prev=$a
    i=$((i - 1))
done
rm -f "$tmp/LastTestsFailed.log"
if ! "$@" -L '^studio$'; then
    sh "$(dirname "$0")/ci_gate_notes.sh" "$build"
    names=$(cut -d: -f2- "$tmp/LastTestsFailed.log" 2>/dev/null | paste -sd'|' -)
    echo "::warning::Studio red (holds nothing here): ${names:-the run itself}"
fi

for f in LastTest.log LastTestsFailed.log; do
    if [ -f "$kept/$f" ]; then
        cp "$kept/$f" "$tmp/$f"
    else
        rm -f "$tmp/$f"
    fi
done
exit "$game"
