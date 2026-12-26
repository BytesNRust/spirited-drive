#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# After a red ctest in CI: run the failed tests once more, but only when EVERY failed test is on the retry list (tests/ci/retry-once.txt) and no more than 3 failed (more is
# a break, not a flake). A test off the list, or one that fails twice, keeps the job red. A green retry leaves a ::warning:: naming the tests and a line in the job's summary;
# tools/flaky_issue.sh reads the warning and opens or updates the issue «flaky: <test>», so a flaky one is seen and fixed, never hidden. Why: on 2026-12-03 net_host_back_single failed once on a busy macOS runner and dropped two queue groups (~2 h).
# Usage: sh tools/ctest_retry_once.sh BUILD_DIR LIST CTEST_COMMAND...   e.g. sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest
# The rerun prints ctest's own lines only (no --output-on-failure): the Gate's log is public. The failed tests' GATE-LOG lines are printed first (tools/ci_gate_notes.sh).
set -eu
build=${1:?build dir}
list=${2:?retry list}
shift 2
[ $# -gt 0 ] || { echo "ctest_retry_once: no ctest command"; exit 2; }
failed=$build/Testing/Temporary/LastTestsFailed.log
[ -s "$failed" ] || { echo "ctest_retry_once: no failed tests recorded in $failed: not a test failure, no retry"; exit 1; }
patterns=$(grep -vE '^[[:space:]]*(#|$)' "$list" || true)
[ -n "$patterns" ] || { echo "ctest_retry_once: $list lists nothing"; exit 1; }
count=$(grep -c . "$failed" || true)
[ "$count" -le 3 ] || { echo "ctest_retry_once: $count tests failed: a break, not a flake: no retry"; exit 1; }
names=""
for name in $(cut -d: -f2- "$failed"); do
    if printf '%s\n' "$name" | grep -qE "$(printf '%s\n' "$patterns" | paste -sd'|' -)"; then
        names="$names${names:+|}$name"
    else
        echo "ctest_retry_once: $name failed and is not on the retry list: no retry"
        exit 1
    fi
done
sh "$(dirname "$0")/ci_gate_notes.sh" "$build"   # what the failed tests said, before the retry writes the test log again
echo "ctest_retry_once: once more: $names"
if "$@" --test-dir "$build" -R "^($names)\$" --timeout 1200; then
    echo "::warning::passed on the second try (flaky, tell its author): $names"
    [ -z "${GITHUB_STEP_SUMMARY:-}" ] || echo "Passed on the second try (flaky): $names" >> "$GITHUB_STEP_SUMMARY"
    exit 0
fi
echo "ctest_retry_once: failed twice: $names"
exit 1
