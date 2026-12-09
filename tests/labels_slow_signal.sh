#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# No test is labelled both slow and signal (CMakeLists.txt): no blocking run has a signal test, so slow would only count it twice, and a refresh of
# tests/ci/costs-release.txt would look as if it took it out of the queue. Reads this build's labels (ctest -N), so it needs a configured build.
# And every name in CI's lists (tests/ci/costs-*.txt, signal.txt) is a test, and every pattern of tests/ci/retry-once.txt matches one: a test taken
# out of the tree leaves no line behind. A name this build has no test for still counts when CMakeLists.txt adds it by that name (add_test(NAME name
# under another platform's or option's if).
# Exits 77 when the build has no signal test (no CD data): the checks would prove nothing.
# The names check runs only with a build that has the CD data (4th argument cd): a build without it has not registered the tests that need it.
# usage: labels_slow_signal.sh CTEST BUILD_DIR SOURCE_DIR cd|nocd
set -u
ctest=${1:?usage: labels_slow_signal.sh CTEST BUILD_DIR SOURCE_DIR cd|nocd}
build=${2:?usage: labels_slow_signal.sh CTEST BUILD_DIR SOURCE_DIR cd|nocd}
src=${3:?usage: labels_slow_signal.sh CTEST BUILD_DIR SOURCE_DIR cd|nocd}
cd_data=${4:?usage: labels_slow_signal.sh CTEST BUILD_DIR SOURCE_DIR cd|nocd}
names() { "$ctest" --test-dir "$build" -N -L "^$1\$" | sed -n 's/^ *Test *#[0-9]*: *\([A-Za-z0-9_.-]*\) *$/\1/p' | sort; }
slow=$(names slow) || { echo "labels_slow_signal: ctest -N -L slow failed"; exit 1; }
signal=$(names signal) || { echo "labels_slow_signal: ctest -N -L signal failed"; exit 1; }
[ -n "$signal" ] || { echo "labels_slow_signal: no test is labelled signal in this build (its e2e tests need the CD data): nothing to check"; exit 77; }
both=$(printf '%s\n' "$signal" | while read -r t; do printf '%s\n' "$slow" | grep -qFx -- "$t" && echo "$t"; done)
[ -z "$both" ] || { echo "labels_slow_signal: labelled both slow and signal:" $both; exit 1; }

if [ "$cd_data" != cd ]; then
    echo "labels_slow_signal: $(printf '%s\n' "$slow" | grep -c .) slow, $(printf '%s\n' "$signal" | grep -c .) signal, none both; no CD data in this build: the names in tests/ci's lists are not checked"
    exit 0
fi
all=$("$ctest" --test-dir "$build" -N | sed -n 's/^ *Test *#[0-9]*: *\([A-Za-z0-9_.-]*\) *$/\1/p' | sort) || { echo "labels_slow_signal: ctest -N failed"; exit 1; }
added=$(sed -n 's/.*add_test(NAME \([A-Za-z0-9_.-]*\)[ )].*/\1/p' "$src/CMakeLists.txt" | sort -u) || exit 1
dead=$(printf '%s\n%s\n' "$all" "$added" | awk 'FNR == NR { known[$0] = 1; next } !/^#/ && NF && !($NF in known) { f = FILENAME; sub(/.*\//, "", f); print f ":" $NF }' - \
    "$src"/tests/ci/costs-*.txt "$src/tests/ci/signal.txt") || exit 1
while IFS= read -r re; do
    case $re in '' | '#'*) continue ;; esac
    printf '%s\n' "$all" | grep -qE -- "$re" || dead="$dead retry-once.txt:$re"
done < "$src/tests/ci/retry-once.txt"
[ -z "$dead" ] || { echo "labels_slow_signal: no test by these names (taken out of the tree? drop their lines):" $dead; exit 1; }
echo "labels_slow_signal: $(printf '%s\n' "$slow" | grep -c .) slow, $(printf '%s\n' "$signal" | grep -c .) signal, none both; every name in tests/ci's lists is a test"
