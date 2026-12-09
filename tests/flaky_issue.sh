#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/flaky_issue.sh with a fake gh: one issue «flaky: <test>» per test a job's warning says passed on the second try, a comment on the open one, nothing when none did,
# other warnings and names that are not test names left out, a refusal of bad arguments and of a gh that fails.
set -eu
src=${1:?source dir}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
# the fake gh: its calls go to $work/asked; FAKE_JOBS the run's job ids (as the -q filter prints them), FAKE_NOTES_<id> a job's warnings, FAKE_OPEN_<test> an open issue's number
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_FAILS:-}" != 1 ] || exit 1
case "$*" in
"api --paginate repos/o/r/actions/runs/42/jobs"*) printf '%s\n' $FAKE_JOBS ;;
"api repos/o/r/check-runs/"*)
    id=${2#repos/o/r/check-runs/}; id=${id%/annotations}
    eval "printf '%s\n' \"\${FAKE_NOTES_$id:-}\"" ;;
"issue list"*)
    for a in "$@"; do case $a in '"flaky: '*) t=${a#\"flaky: }; t=${t%%\"*} ;; esac; done
    eval "v=\${FAKE_OPEN_$t:-}"; [ -z "$v" ] || echo "$v" ;;
esac
SH
chmod +x "$work/gh"
run() { rm -f "$work/asked"; out=$(env W="$work" GH="$work/gh" RUN_ID=42 REPO=o/r RUN_URL=https://example.invalid/run/42 DATE=2026-12-08 "$@" sh "$src/tools/flaky_issue.sh" 2>&1); rc=$?; }

# two jobs: one with a flaky pair and another warning, one with nothing; one of the two has an open issue
set +e
run FAKE_JOBS='7 8' FAKE_NOTES_7="$(printf 'passed on the second try (flaky, tell its author): hud_cycle_walk|port_log\nthe build has a warning')" FAKE_OPEN_port_log=55
set -e
[ $rc -eq 0 ] || fail "status $rc: $out"
grep -q '^issue create -R o/r --title flaky: hud_cycle_walk ' "$work/asked" && grep -qF -e '--label tech-debt' "$work/asked" || fail "no issue for hud_cycle_walk: $(cat "$work/asked")"
grep -q '^issue comment 55 -R o/r --body Passed on the second try again on 2026-12-08. Run: https://example.invalid/run/42$' "$work/asked" || fail "no comment on port_log's open issue: $(cat "$work/asked")"
[ "$(grep -c '^issue create' "$work/asked")" -eq 1 ] || fail "an issue was opened for a test with an open one: $(cat "$work/asked")"
grep -qF 'check-runs/8/annotations' "$work/asked" || fail "the second job's warnings were not read"
grep -qF 'tests/ci/flaky.txt' "$work/asked" && grep -qF 'owner: the maintainers assign' "$work/asked" || fail "the issue does not say what comes next: $(cat "$work/asked")"
grep -q '@' "$work/asked" && fail "the issue mentions someone with @"
# no flaky warning: nothing opened
set +e
run FAKE_JOBS='7' FAKE_NOTES_7='some other warning'
set -e
[ $rc -eq 0 ] && ! grep -q '^issue' "$work/asked" || fail "a run with no second-try pass touched an issue (status $rc): $out"
# a name that is not a test name is dropped
set +e
run FAKE_JOBS='7' FAKE_NOTES_7='passed on the second try (flaky, tell its author): bad name;rm'
set -e
! grep -q '^issue' "$work/asked" || fail "a name that is not a test name reached an issue: $(cat "$work/asked")"
# bad arguments and a failing gh
set +e
run RUN_ID=x; [ $rc -eq 1 ] || fail "RUN_ID x was taken"
run REPO=or; [ $rc -eq 1 ] || fail "REPO or was taken"
run DATE=8-12-2026; [ $rc -eq 1 ] || fail "a bad DATE was taken"
run FAKE_JOBS='7' FAKE_FAILS=1; [ $rc -eq 1 ] || fail "a failing gh was not reported (status $rc)"
set -e
echo "flaky_issue: ok"
