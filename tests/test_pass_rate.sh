#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/test_pass_rate.sh with a made-up gh and made-up job logs: per machine and build, the tests under the threshold; a failure the retry passed counts;
# a step's log (in its job's folder) is not counted twice; every attempt is read; a run's logs are fetched once (the cache); a gh that fails is status 2;
# --flaky counts the jobs where a test failed and then passed, within the days asked; --streak counts passes in a row, the newest runs first
# usage: test_pass_rate.sh REPO
set -u
repo=${1:?usage: test_pass_rate.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
command -v python3 > /dev/null || { echo "skip: no python3"; exit 77; }

# the made-up gh: run list -w WF prints $work/runs-WF ("ID ATTEMPTS CREATED" lines: the -q filter's output), api .../runs/ID/attempts/A/logs the zip $work/zips/ID-A.zip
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
echo "11 2 2026-12-08T09:00:00Z" > "$work/runs-queue.yml"
echo "21 1 2026-12-07T03:00:00Z" > "$work/runs-nightly.yml"
echo "31 1 2026-12-06T12:00:00Z" > "$work/runs-validate.yml"
zip 11-1 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 1 alpha)|$(f 2 beta)|$(p 3 gamma)" \
    "linux _ linux · sanitizers + CD · 1_8/5_Test.txt=$(f 1 alpha)" "2_linux _ plan.txt=nothing here"
zip 11-2 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 1 alpha)|$(f 2 beta)|$(p 2 beta)|$(p 3 gamma)"
zip 21-1 "1_nightly · full gate _ macos · sanitizers + CD · 1_2.txt=$(p 1 alpha)|$(t 4 delta)" \
    "2_nightly · checks _ macos (Intel) · tests.txt=$(p 1 alpha)" "3_nightly · checks _ windows · downloads build.txt=$(f 5 epsilon)"
zip 31-1 "1_validate · mac · tests + CD (1).txt=$(p 1 alpha)|$(f 6 zeta)" "2_validate · mac · tests + CD (2).txt=$(p 6 zeta)"

chmod +x "$work/gh"
printf '# the signal tests\nzeta\n' > "$work/signal.txt"   # a made-up signal list: zeta (and an empty one for the other cases)
: > "$work/none.txt"
export FAKE_DIR="$work" GH="$work/gh" PASS_RATE_CACHE="$work/cache" PASS_RATE_SIGNAL="$work/none.txt"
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
PASS_RATE_SIGNAL="$work/signal.txt" run 20
[ $rc -eq 0 ] || fail "status $rc with a signal list: $err"
printf '%s\n' "$out" | grep -q zeta && fail "a signal test is in the blocking tests' rates: $out"
want ' *0.0 %  0/2  linux asan  beta'
PASS_RATE_SIGNAL="$work/signal.txt" run --signal 20
want ' 50.0 %  1/2  macos release  zeta'
printf '%s\n' "$out" | grep -q 'beta\|delta' && fail "--signal lists a blocking test: $out"
PASS_RATE_SIGNAL="$work/signal.txt" run --signal --streak 20 zeta
[ $rc -eq 2 ] || fail "--signal --streak is status $rc, not 2"
PASS_RATE_SIGNAL="$work/none.txt"
echo "41 1 2026-12-08T11:00:00Z" > "$work/runs-validate.yml"
run 20
[ $rc -eq 0 ] || fail "a run whose logs are gone fails the list (status $rc): $err"
printf '%s\n' "$err" | grep -q "run 41 (attempt 1) could not be read" || fail "a run whose logs are gone is not said: $err"
FAKE_GH_FAILS=1 run 20
unset FAKE_GH_FAILS   # a variable set for a function call stays set in some shells
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2"
run 0
[ $rc -eq 2 ] || fail "RUNS 0 is status $rc, not 2"
echo "11 2" > "$work/runs-queue.yml"
run 20
[ $rc -eq 2 ] || fail "a run with no date is status $rc, not 2"

# --flaky: beta failed then passed in run 11's second attempt only, zeta (validate) never in one job; two more Queue runs make beta 3 runs, kappa 1 run (in two jobs of run 12: not listed)
zip 12-1 "1_linux _ linux · sanitizers + CD · 2_8.txt=$(f 2 beta)|$(p 2 beta)|$(f 7 kappa)|$(p 7 kappa)" "3_linux _ linux · sanitizers + CD · 3_8.txt=$(f 7 kappa)|$(p 7 kappa)"   # kappa failed then passed in two jobs of run 12: one run
zip 13-1 "1_linux _ linux · sanitizers + CD · 2_8.txt=$(f 2 beta)|$(p 2 beta)" "2_macos _ macos · tests + CD · 1_2.txt=$(f 2 beta)|$(p 2 beta)"
printf '11 2 2026-12-08T09:00:00Z\n12 1 2026-12-07T09:00:00Z\n13 1 2026-12-06T09:00:00Z\n' > "$work/runs-queue.yml"
echo "31 1 2026-12-06T12:00:00Z" > "$work/runs-validate.yml"
: > "$work/asked"
run --flaky
[ $rc -eq 0 ] || fail "--flaky status $rc: $err"
want '  3  linux asan  beta'
printf '%s\n' "$out" | grep -q 'alpha\|gamma\|kappa\|zeta\|macos' && fail "--flaky lists a test that only passed, or counted less than twice: $out"
grep -q -- "-w queue.yml -L 1000 --status completed --created >=20" "$work/asked" || fail "--flaky does not ask for the runs since a date: $(cat "$work/asked")"
run --flaky 3x
[ $rc -eq 2 ] || fail "--flaky 3x is status $rc, not 2"

# --streak: beta on linux asan: 13 failed, then 12 and 11 (attempt 2, newer than attempt 1) failed in the job too; alpha passes everywhere it ran
zip 14-1 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 2 beta)|$(p 1 alpha)"
zip 15-1 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 2 beta)"
printf '15 1 2026-12-08T22:00:00Z\n14 1 2026-12-08T21:00:00Z\n11 2 2026-12-08T09:00:00Z\n' > "$work/runs-queue.yml"
run --streak 20 beta alpha omega
[ $rc -eq 0 ] || fail "--streak status $rc: $err"
want '  2  linux  beta'
want '  3  linux  alpha'
want '  2  macos  alpha'   # its two builds together: run 21 (asan) and 31 (release)
want '# omega: no job ran it'
printf '%s\n' "$out" | grep -q '^ready:' && fail "--streak calls ready a test under 5 or not on all three machines: $out"
for r in 16 17 18 19; do
    zip $r-1 "1_linux _ linux · sanitizers + CD · 1_8.txt=$(p 1 alpha)" "2_macos _ macos · sanitizers + CD · 1_2.txt=$(p 1 alpha)" \
        "3_nightly · checks _ macos (Intel) · tests.txt=$(p 1 alpha)"
done
zip 20-1 "1_nightly · checks _ macos (Intel) · tests.txt=$(p 1 alpha)"
printf '16 1 2026-12-09T01:00:00Z\n17 1 2026-12-09T02:00:00Z\n18 1 2026-12-09T03:00:00Z\n19 1 2026-12-09T04:00:00Z\n20 1 2026-12-09T05:00:00Z\n' >> "$work/runs-queue.yml"
run --streak 20 alpha
want '  6  macos  alpha'
want '  6  mac-intel  alpha'
want 'ready: alpha'
zip 22-1 "1_nightly · checks _ macos (Intel) · tests.txt=$(f 1 alpha)"
echo "22 1 2026-12-09T06:00:00Z" >> "$work/runs-queue.yml"
run --streak 20 alpha
want '  0  mac-intel  alpha'
want 'ready: alpha'   # the Intel Mac (its weekly signal run) is reported but does not hold a test back
# a run whose release and asan jobs on one machine both ran it is one step, not two; one red job of the two ends the streak
zip 23-1 "1_macos _ macos · tests + CD · 1_2.txt=$(p 1 alpha)" "2_macos _ macos · sanitizers + CD · 1_2.txt=$(p 1 alpha)"
echo "23 1 2026-12-09T07:00:00Z" >> "$work/runs-queue.yml"
run --streak 20 alpha
want '  7  macos  alpha'
zip 24-1 "1_macos _ macos · tests + CD · 1_2.txt=$(p 1 alpha)" "2_macos _ macos · sanitizers + CD · 1_2.txt=$(f 1 alpha)"
echo "24 1 2026-12-09T08:00:00Z" >> "$work/runs-queue.yml"
run --streak 20 alpha
want '  0  macos  alpha'
printf '%s\n' "$out" | grep -q '^ready:' && fail "--streak calls ready a test whose newest job failed: $out"
# ready on linux and macos alone: a test no Intel job ran
for r in 25 26 27 28 29; do
    zip $r-1 "1_linux _ linux · tests + CD · 1_5.txt=$(p 1 eta)" "2_macos _ macos · tests + CD · 1_2.txt=$(p 1 eta)"
    echo "$r 1 2026-12-09T1$((r - 25)):00:00Z" >> "$work/runs-queue.yml"
done
run --streak 20 eta
want '  5  linux  eta'
want '  5  macos  eta'
want 'ready: eta'
run --streak 20
[ $rc -eq 2 ] || fail "--streak with no test is status $rc, not 2"

# a test gone from the tree: omicron ran (red, then green on the retry, in two jobs) in the Queue's run 52 only, older than its two newest runs with results (53 and 54; 55 built
# nothing). It is left out of the rates and --flaky, and said. Still counted: pi, red in 53 and moved to another shard in 54, and rho, whose
# run 54's second attempt re-ran only its red job (rho is in the first). --streak still counts omicron (it was given)
zip 52-1 "1_linux _ linux · tests + CD · 1_5.txt=$(f 3 omicron)|$(p 3 omicron)|$(p 2 pi)|$(p 4 rho)" "2_linux _ linux · tests + CD · 2_5.txt=$(f 3 omicron)|$(p 3 omicron)"
zip 53-1 "1_linux _ linux · tests + CD · 1_5.txt=$(f 2 pi)|$(p 4 rho)"
zip 54-1 "1_linux _ linux · tests + CD · 1_5.txt=$(f 5 sigma)|$(p 4 rho)" "2_linux _ linux · tests + CD · 2_5.txt=$(p 2 pi)"
zip 54-2 "1_linux _ linux · tests + CD · 1_5.txt=$(p 5 sigma)"
zip 55-1 "2_linux _ plan.txt=the build failed"
printf '55 1 2026-12-10T04:00:00Z\n54 2 2026-12-10T03:00:00Z\n53 1 2026-12-10T02:00:00Z\n52 1 2026-12-10T01:00:00Z\n' > "$work/runs-queue.yml"
: > "$work/runs-nightly.yml"
: > "$work/runs-validate.yml"
run 20
[ $rc -eq 0 ] || fail "status $rc with a gone test: $err"
want '# left out, no result in the newest 2 runs of any workflow (gone from the tree): omicron'
want ' 66.7 %  2/3  linux release  pi'
want ' 50.0 %  1/2  linux release  sigma'
printf '%s\n' "$out" | grep -q ' %  .*omicron' && fail "a gone test is in the rates: $out"
printf '%s\n' "$out" | grep -q ' %  .*rho' && fail "a test that always passed is in the rates: $out"
run --flaky 3650
want '# left out, no result in the newest 2 runs of any workflow (gone from the tree): omicron'
printf '%s\n' "$out" | grep -q '^ *[0-9].*omicron' && fail "--flaky counts a gone test: $out"
run --streak 20 omicron
want '  0  linux  omicron'
printf '%s\n' "$out" | grep -q 'left out' && fail "--streak leaves out a test it was given: $out"

[ "$failures" = 0 ] || exit 1
echo ok
