#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# No test is labelled both slow and signal (CMakeLists.txt): no blocking run has a signal test, so slow would only count it twice, and a refresh of
# tests/ci/costs-release.txt would look as if it took it out of the queue. Reads this build's labels (ctest -N), so it needs a configured build.
# Exits 77 when the build has no signal test (no CD data): the check would prove nothing.
# usage: labels_slow_signal.sh CTEST BUILD_DIR
set -u
ctest=${1:?usage: labels_slow_signal.sh CTEST BUILD_DIR}
build=${2:?usage: labels_slow_signal.sh CTEST BUILD_DIR}
names() { "$ctest" --test-dir "$build" -N -L "^$1\$" | sed -n 's/^ *Test *#[0-9]*: *\([A-Za-z0-9_.-]*\) *$/\1/p' | sort; }
slow=$(names slow) || { echo "labels_slow_signal: ctest -N -L slow failed"; exit 1; }
signal=$(names signal) || { echo "labels_slow_signal: ctest -N -L signal failed"; exit 1; }
[ -n "$signal" ] || { echo "labels_slow_signal: no test is labelled signal in this build (its e2e tests need the CD data): nothing to check"; exit 77; }
both=$(printf '%s\n' "$signal" | while read -r t; do printf '%s\n' "$slow" | grep -qFx -- "$t" && echo "$t"; done)
if [ -n "$both" ]; then
    echo "labels_slow_signal: labelled both slow and signal:" $both
    exit 1
fi
echo "labels_slow_signal: $(printf '%s\n' "$slow" | grep -c .) slow, $(printf '%s\n' "$signal" | grep -c .) signal, none both"
