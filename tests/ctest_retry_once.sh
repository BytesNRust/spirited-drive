#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/ctest_retry_once.sh with a fake ctest: retries only when every failed test is on the list, keeps red what fails twice or is off the list, and asks ctest for
# exactly the failed names.
set -eu
src=${1:?source dir}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
list=$work/retry.txt
printf '%s\n' '# comment' '' '^net_' '_walk$' > "$list"
fake=$work/fake_ctest
# the fake records its arguments and exits with FAKE_RC
printf '%s\n' '#!/bin/sh' 'printf "%s\n" "$*" > "$FAKE_LOG"' 'exit "${FAKE_RC:-0}"' > "$fake"
chmod +x "$fake"
export FAKE_LOG="$work/args"
mkdir -p "$work/b/Testing/Temporary"
failed=$work/b/Testing/Temporary/LastTestsFailed.log
run() { sh "$src/tools/ctest_retry_once.sh" "$work/b" "$list" "$fake" > "$work/out" 2>&1; }

# every failed test listed, green retry: passes, warns, asks for exactly those names
printf '%s\n' '722:net_host_back_single' '660:hud_cycle_walk' > "$failed"
rm -f "$FAKE_LOG"
FAKE_RC=0 run || fail "a listed test green on retry should pass: $(cat "$work/out")"
grep -q '^::warning::passed on the second try' "$work/out" || fail "no warning on a green retry"
grep -qxF -- "--test-dir $work/b -R ^(net_host_back_single|hud_cycle_walk)\$ --timeout 1200" "$FAKE_LOG" || fail "wrong ctest call: $(cat "$FAKE_LOG")"
# and a line in the job's summary when there is one
rm -f "$work/summary"
GITHUB_STEP_SUMMARY=$work/summary FAKE_RC=0 run || fail "a green retry with a summary failed"
grep -qxF 'Passed on the second try (flaky): net_host_back_single|hud_cycle_walk' "$work/summary" || fail "no summary line: $(cat "$work/summary" 2>/dev/null)"

# what the failed test said in its GATE-LOG line is printed before the retry, which writes LastTest.log again: without it a test that passes on the second try never says why it failed
printf '%s\n' 'GATE-LOG: hud_cycle_walk : no HUD after F7' > "$work/b/Testing/Temporary/LastTest.log"
printf '%s\n' '#!/bin/sh' ": > '$work/b/Testing/Temporary/LastTest.log'" 'exit 0' > "$work/rewrites_ctest"
chmod +x "$work/rewrites_ctest"
sh "$src/tools/ctest_retry_once.sh" "$work/b" "$list" "$work/rewrites_ctest" > "$work/out" 2>&1 || fail "green retry: $(cat "$work/out")"
grep -qx 'gate note: hud_cycle_walk : no HUD after F7' "$work/out" || fail "the first failure's note is lost: $(cat "$work/out")"

# more than 3 failed: a break, no retry
printf '%s\n' '1:net_a' '2:net_b' '3:net_c' '4:net_d' > "$failed"
rm -f "$FAKE_LOG"
FAKE_RC=0 run && fail "4 failed tests were retried"
[ ! -e "$FAKE_LOG" ] || fail "ctest ran again for 4 failed tests"

# listed but red twice: fails
FAKE_RC=8 run && fail "a test red twice should fail"

# one failed test off the list: no retry at all
printf '%s\n' '722:net_host_back_single' '616:ui_kit_check' > "$failed"
rm -f "$FAKE_LOG"
FAKE_RC=0 run && fail "a failed test off the list should fail"
[ ! -e "$FAKE_LOG" ] || fail "ctest ran again for a test off the list"
grep -q 'ui_kit_check failed and is not on the retry list' "$work/out" || fail "no reason given: $(cat "$work/out")"

# a name that only contains a pattern's word in the middle is not listed (anchors hold)
printf '%s\n' '1:my_net_thing' > "$failed"
FAKE_RC=0 run && fail "my_net_thing is not ^net_"

# no failed-tests file (a build or ctest error, not a test's): no retry
rm -f "$failed"
FAKE_RC=0 run && fail "no LastTestsFailed.log should fail"

# the real list takes any test (a pass on the second try opens its issue: tools/flaky_issue.sh)
grep -qxF '^.+$' "$src/tests/ci/retry-once.txt" || fail "tests/ci/retry-once.txt does not take any test"
echo "ctest_retry_once: ok"
