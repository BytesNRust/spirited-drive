#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/test_pass_rate.sh with a made-up gh and made-up job logs: per machine and build, the tests under the threshold; a failure the retry passed counts;
# a step's log (in its job's folder) is not counted twice; every attempt is read; a run's logs are fetched once (the cache); a gh that fails is status 2
# usage: test_pass_rate.sh REPO
set -u
repo=${1:?usage: test_pass_rate.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
command -v python3 > /dev/null || { echo "skip: no python3"; exit 77; }

# the made-up gh: run list -w WF prints $work/runs-WF ("ID ATTEMPTS" lines: the -q filter's output), api .../runs/ID/attempts/A/logs the zip $work/zips/ID-A.zip
mkdir "$work/zips"
cat > "$work/gh" <<'EOF'
#!/bin/sh
set -u
echo "$*" >> "$FAKE_DIR/asked"
case $1 in
run)
    [ -n "${FAKE_GH_FAILS:-}" ] && exit 1
    while [ $# -gt 0 ]; do [ "$1" = -w ] && wf=$2; shift; done
    cat "$FAKE_DIR/runs-$wf" 2>/dev/null; exit 0 ;;
api)
    f=$(echo "$2" | sed -n 's|.*/runs/\([0-9]*\)/attempts/\([0-9]*\)/logs$|\1-\2|p')
    [ -f "$FAKE_DIR/zips/$f.zip" ] || exit 1
    cat "$FAKE_DIR/zips/$f.zip" ;;
esac
EOF
# zip ID-A JOB=LINES... : a run attempt's logs, one job's log a file; a JOB with a / is a step's log in a job's folder; LINES split at |
zip() {
    python3 -I - "$work/zips/$1.zip" "$@" <<'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], 'w') as z:
    for job in sys.argv[3:]:
        name, lines = job.split('=', 1)
        z.writestr(name, '\n'.join('2026-12-08T10:00:00.0000000Z ' + l for l in lines.split('|')) + '\n')
PY
}
p() { printf '  1/9 Test #%d: %s ....................   Passed    1.00 sec' "$1" "$2"; }
f() { printf '  2/9 Test #%d: %s ....................***Failed   75.00 sec' "$1" "$2"; }
t() { printf '  3/9 Test #%d: %s ....................***Timeout 300.00 sec' "$1" "$2"; }

# the Queue: run 11 with Linux ASan shards (one a re-run's second attempt), the Nightly: run 21 with a Mac, an Intel Mac and Windows, Validate: run 31
echo "11 2" > "$work/runs-queue.yml"
echo "21 1" > "$work/runs-nightly.yml"
echo "31 1" > "$work/runs-validate.yml"
zip 11-1 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 1 alpha)|$(f 2 beta)|$(p 3 gamma)" \
    "linux _ linux · sanitizers + CD · 1_8/5_Test.txt=$(f 1 alpha)" "2_linux _ plan.txt=nothing here"
zip 11-2 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 1 alpha)|$(f 2 beta)|$(p 2 beta)|$(p 3 gamma)"
zip 21-1 "1_nightly · full gate _ macos · sanitizers + CD · 1_2.txt=$(p 1 alpha)|$(t 4 delta)" \
    "2_nightly · checks _ macos (Intel) · tests.txt=$(p 1 alpha)" "3_nightly · checks _ windows · downloads build.txt=$(f 5 epsilon)"
zip 31-1 "1_validate · mac · tests + CD (1).txt=$(p 1 alpha)|$(f 6 zeta)" "2_validate · mac · tests + CD (2).txt=$(p 6 zeta)"

chmod +x "$work/gh"
export FAKE_DIR="$work" GH="$work/gh" PASS_RATE_CACHE="$work/cache"
run() { out=$(sh "$repo/tools/test_pass_rate.sh" "$@" 2> "$work/err"); rc=$?; err=$(cat "$work/err"); }
: > "$work/asked"
run 20
[ $rc -eq 0 ] || fail "status $rc: $out $err"
want() { printf '%s\n' "$out" | grep -qx -e "$1" || fail "no line '$1' in: $out"; }
want ' *0.0 %  0/2  linux asan  beta'
want '# linux asan: 2 jobs'
want ' *0.0 %  0/1  macos asan  delta'
want ' *0.0 %  0/1  windows release  epsilon'
want '# mac-intel release: 1 jobs'
want ' 50.0 %  1/2  macos release  zeta'
printf '%s\n' "$out" | grep -q 'alpha\|gamma' && fail "a test that always passed is listed (or a step's log was counted): $out"
printf '%s\n' "$out" | grep -q 'plan' && fail "a job with no tests is counted: $out"
[ "$(printf '%s\n' "$out" | grep -c ' %  ')" -eq 4 ] || fail "not 4 tests listed: $out"
printf '%s\n' "$out" | head -1 | grep -q '^#' || fail "the jobs' counts do not come first: $out"
grep -q "run list -w queue.yml -L 20 --status completed" "$work/asked" || fail "the Queue's runs were not asked for: $(cat "$work/asked")"
for a in 11/attempts/1 11/attempts/2 21/attempts/1 31/attempts/1; do grep -q "runs/$a/logs" "$work/asked" || fail "the logs of $a were not asked for"; done
: > "$work/asked"
run 20 50
[ $rc -eq 0 ] || fail "status $rc with 50 %: $out $err"
printf '%s\n' "$out" | grep -q zeta && fail "a test at 50 % is listed under 50 %: $out"
grep -q "/logs" "$work/asked" && fail "logs already kept were fetched again: $(cat "$work/asked")"
echo "41 1" > "$work/runs-validate.yml"
run 20
[ $rc -eq 0 ] || fail "a run whose logs are gone fails the list (status $rc): $err"
printf '%s\n' "$err" | grep -q "run 41 (attempt 1) could not be read" || fail "a run whose logs are gone is not said: $err"
FAKE_GH_FAILS=1 run 20
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2"
run 0
[ $rc -eq 2 ] || fail "RUNS 0 is status $rc, not 2"

[ "$failures" = 0 ] || exit 1
echo ok
