#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The tests a ctest run SKIPPED or did not run (its own lines "Test #N: name ....***Skipped" and "***Not Run"), against the list of those expected (tests/ci/nightly-skips.txt:
# a "system name" line for each): a test not listed fails, so a skip in the Nightly is not a quiet pass (the Gate does the same for its own runs: tools/gate_candidate.sh).
# ctest's LastTest.log says "Test Passed" for a skipped test, so this reads ctest's output saved to a file (ctest ... 2>&1 | tee FILE). For a public log it prints the names
# alone (letters, digits, _), never the rest of a line.
# usage: ci_skips_red.sh CTEST_OUTPUT_FILE EXPECTED linux|macos|windows
set -u
usage="usage: ci_skips_red.sh CTEST_OUTPUT_FILE EXPECTED linux|macos|windows"
out=${1:?$usage}
list=${2:?$usage}
system=${3:?$usage}
[ -f "$out" ] || { echo "skips: no ctest output"; exit 1; }
[ -f "$list" ] || { echo "skips: no list of the expected ones"; exit 1; }
grep -aq "tests passed" "$out" || { echo "skips: the output has no ctest summary"; exit 1; }
names=$(grep -aE "Test +#[0-9]+: [A-Za-z0-9_.-]+ [. ]*\*\*\*(Skipped|Not Run)" "$out" | sed -E 's/.*Test +#[0-9]+: ([A-Za-z0-9_.-]+) .*/\1/' | sort -u)
if [ -z "$names" ]; then echo "skips: 0"; exit 0; fi
echo "skips: $(printf '%s\n' "$names" | wc -l | tr -d ' ')"
status=0
for name in $names; do
    grep -qx "$system $name" "$list" || { echo "skips: NOT EXPECTED on $system: $name"; status=1; }
done
exit $status
