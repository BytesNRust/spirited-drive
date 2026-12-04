#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The parts of tests that said "SKIPPED-PART: name: ..." in a build's last ctest run, against the list of those expected (tests/ci/skipped-parts.txt: a "system name" line
# for each): a part not listed, or skipped more times than it is listed, fails, so a new skip is not a quiet pass. For a public log, it prints the names alone (letters,
# digits, _), never the rest of the line or of the test log, which carry what the tests read from the CD.
# usage: ci_skipped_parts.sh BUILD_DIR EXPECTED linux|macos|windows
set -u
usage="usage: ci_skipped_parts.sh BUILD_DIR EXPECTED linux|macos|windows"
log=${1:?$usage}/Testing/Temporary/LastTest.log
list=${2:?$usage}
system=${3:?$usage}
[ -f "$log" ] || { echo "skipped parts: no test log"; exit 1; }
[ -f "$list" ] || { echo "skipped parts: no list of the expected ones"; exit 1; }
# the name of each such line; "?" for a line that has none
names=$(grep -a SKIPPED-PART "$log" | sed -e 's/^.*SKIPPED-PART: \([A-Za-z0-9_][A-Za-z0-9_]*\):.*$/\1/' -e '/SKIPPED-PART/s/.*/?/' | sort)
if [ -z "$names" ]; then echo "skipped parts: 0"; exit 0; fi
echo "skipped parts: $(printf '%s\n' "$names" | wc -l | tr -d ' ') ($(printf '%s\n' "$names" | tr '\n' ' ' | sed 's/ $//'))"
status=0
for name in $(printf '%s\n' "$names" | uniq | sed 's/^?$/:/'); do
    if [ "$name" = : ]; then echo "skipped parts: NOT EXPECTED: (a line with no name)"; status=1; continue; fi
    said=$(printf '%s\n' "$names" | grep -cx "$name")
    listed=$(grep -cx "$system $name" "$list")
    [ "$said" -le "$listed" ] || { echo "skipped parts: NOT EXPECTED: $name"; status=1; }
done
exit $status
