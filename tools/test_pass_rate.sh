#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# How often each test passes in CI, per machine and build: reads ctest's own lines ("Test #N: name ... Passed") in the job logs of the last RUNS
# finished runs (green or red; cancelled ones are left out) of the Queue, the Nightly and Validate, every attempt of each (a re-run's first try
# counts), and lists the tests that passed in less than PERCENT % of the jobs that ran them, the worst first:
#   RATE %  PASSED/JOBS  MACHINE BUILD  TEST        (MACHINE: linux, macos, mac-intel or windows; BUILD: asan for the sanitizer jobs, release for the others)
# A test that failed and then passed on ctest_retry_once.sh's retry counts as failed in that job. A Queue run's red can be its pull request's own.
# --flaky [DAYS]: the runs created in the last DAYS days (default 7), and the tests that failed and then passed on the retry in 2 runs or more (jobs of one run count once),
#   the most first (tests/ci/flaky.txt's input):   RUNS  MACHINE BUILD  TEST   (a test counted on two machines has a line for each)
# --streak RUNS TEST...: for each TEST, per machine (its two builds together), its passes in a row in the newest run attempts that ran it (a
#   failure in any of the attempt's jobs ends it):   STREAK  MACHINE  TEST; then "ready: TEST" for one with 5 or more on linux and macos (and on windows if it ran there); mac-intel is listed but holds nothing back (its signal run is weekly).
# The logs are kept in PASS_RATE_CACHE (default ~/.cache/spirited-drive/pass-rate; a finished run's logs never change, so each is fetched once;
# kept 30 days). GH: the gh command, PASS_RATE_SIGNAL: the signal list (tests/test_pass_rate.sh).
# The rates and --flaky cover the blocking tests: the signal tests (tests/ci/signal.txt, which no blocking run has) are left out; --signal first lists
# those only. --streak counts the tests it is given.
# A test with no result in the newest 2 runs (with results) of any workflow, one renamed or taken out of the tree, is left out of the rates and
# --flaky too, and named on a "# left out" line: it goes once each workflow that ran it has run twice without it.
# usage: test_pass_rate.sh [--signal] [RUNS [PERCENT]] | [--signal] --flaky [DAYS] | --streak RUNS TEST...   (default 20 runs of each workflow, 98 %)
# Exit 0 (the list may be empty), 2 when the runs could not be listed or the arguments are wrong.
set -u
gh=${GH:-gh}
usage() { echo "usage: test_pass_rate.sh [--signal] [RUNS [PERCENT]] | [--signal] --flaky [DAYS] | --streak RUNS TEST..." >&2; exit 2; }
number() { case $1 in '' | *[!0-9]*) usage ;; esac; }
mode=rate
created=
tests=blocking
if [ "${1:-}" = --signal ]; then
    tests=signal
    shift
fi
case ${1:-} in
--flaky)
    mode=flaky
    days=${2:-7}
    number "$days"
    [ $# -le 2 ] || usage
    runs=1000   # gh's most; --created keeps it to the days asked
    param=2
    created=$(python3 -I -c 'import datetime, sys; print((datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(days=int(sys.argv[1]))).strftime("%Y-%m-%dT%H:%M:%SZ"))' "$days") || exit 2
    set --
    ;;
--streak)
    mode=streak
    [ "$tests" = blocking ] || usage   # it counts the tests it is given
    tests=all
    [ $# -ge 3 ] || usage
    runs=$2
    shift 2
    param=5
    ;;
*)
    runs=${1:-20}
    param=${2:-98}
    [ $# -le 2 ] || usage
    set --
    ;;
esac
number "$runs"
number "$param"
[ "$runs" -gt 0 ] || usage
tools=$(cd "$(dirname "$0")" && pwd)
cd "$tools/.." || exit 2   # gh's {owner}/{repo} is this checkout's
name() { sh "$tools/ci_name.sh" "$1"; }   # tests/ci/workflows.txt
workflows=$(name queue_workflow) && workflows="$workflows $(name nightly_workflow) $(name validate_workflow)" ||
    { echo "test_pass_rate: the names of the CI (tests/ci/workflows.txt) are not known" >&2; exit 2; }
cache=${PASS_RATE_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/spirited-drive/pass-rate}
mkdir -p "$cache" || { echo "test_pass_rate: no cache folder $cache" >&2; exit 2; }
find "$cache" -name '*.zip' -mtime +30 -exec rm -f {} + 2>/dev/null
list=$(mktemp) && listed=$(mktemp) || exit 2
trap 'rm -f "$list" "$listed"' EXIT

for wf in $workflows; do
    "$gh" run list -w "$wf" -L "$runs" --status completed ${created:+--created ">=$created"} --json databaseId,attempt,conclusion,createdAt \
        -q '.[] | select(.conclusion == "success" or .conclusion == "failure") | "\(.databaseId) \(.attempt) \(.createdAt)"' > "$listed" ||
        { echo "test_pass_rate: the runs of $wf could not be listed" >&2; exit 2; }
    while read -r id attempts when; do
        case $id$attempts in '' | *[!0-9]*) echo "test_pass_rate: $wf: an answer that is no run: $id $attempts" >&2; exit 2 ;; esac
        case $when in [0-9][0-9][0-9][0-9]-*) ;; *) echo "test_pass_rate: $wf: run $id has no date: $when" >&2; exit 2 ;; esac
        a=1
        while [ "$a" -le "$attempts" ]; do
            zip="$cache/$id-$a.zip"
            if [ ! -s "$zip" ]; then
                if "$gh" api "repos/{owner}/{repo}/actions/runs/$id/attempts/$a/logs" > "$zip.part" 2>/dev/null && [ -s "$zip.part" ]; then
                    mv "$zip.part" "$zip"
                else
                    rm -f "$zip.part"
                    echo "test_pass_rate: the logs of $wf run $id (attempt $a) could not be read: left out" >&2
                fi
            fi
            [ -s "$zip" ] && echo "$when $a $wf $id $zip" >> "$list"
            a=$((a + 1))
        done
    done < "$listed"
done

python3 -I - "$mode" "$param" "$list" "$tests" "${PASS_RATE_SIGNAL:-tests/ci/signal.txt}" "$@" <<'PY'
import re, sys, zipfile
from collections import defaultdict

mode, param, listfile, which, signal_file, wanted = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6:]
try:   # this checkout's signal tests: a ctest name a line, '#' lines are notes
    signal = {l.strip() for l in open(signal_file) if l.strip() and not l.lstrip().startswith('#')}
except FileNotFoundError:
    signal = set()


def counted(test):
    return which == 'all' or (test in signal) == (which == 'signal')
result = re.compile(r'Test +#\d+: (\S+?)(?: \.+)? *(?:\*\*\*)?(Passed|Failed|Timeout|Exception)\b')


def machine(job):
    """the job's machine and build from its name ("linux · sanitizers + CD · 1/8", "validate · mac · tests + CD (1)"), None for one that is neither"""
    job = job.lower()
    build = 'asan' if 'sanitizer' in job else 'release'
    for word, m in (('windows', 'windows'), ('intel', 'mac-intel'), ('mac', 'macos'), ('linux', 'linux')):
        if word in job:
            return m + ' ' + build
    return None


read = {}   # zip: its jobs, every test in them (each zip is read once)


def all_jobs_of(path):
    """each job's (machine build, {test: [result, ...]}) in a run attempt's logs zip, every test"""
    if path in read:
        return read[path]
    read[path] = []
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile):
        print(f"test_pass_rate: {path} is not a zip: left out", file=sys.stderr)
        return read[path]
    for name in z.namelist():
        if '/' in name or not name.endswith('.txt'):   # a job's whole log; its steps' logs are in its folder
            continue
        key = machine(name)
        if key is None:
            continue
        seen = defaultdict(list)
        for line in z.read(name).decode('utf-8', 'replace').splitlines():
            m = result.search(line)
            if m:
                seen[m.group(1)].append(m.group(2) == 'Passed')
        if seen:
            read[path].append((key, seen))
    return read[path]


attempts = []   # (created, attempt, workflow, run, zip), the newest first
for line in open(listfile):
    when, attempt, wf, run, path = line.split(' ', 4)
    attempts.append((when, int(attempt), wf, run, path.strip()))
attempts.sort(reverse=True)

# the tests that still exist: those with a result in the newest NEWEST runs of any workflow that have results (every attempt of such a run, every
# job: a test moved to another shard is still found, a re-run that tried only its red jobs adds to its run, a run with no results (its build
# failed) is passed over). A test renamed or taken out of the tree is left out of the rates and --flaky: its old reds tell nothing now.
# --streak counts the tests it is given.
NEWEST = 2
newest_runs = defaultdict(list)   # workflow: its runs with results, the newest first
for _, _, wf, run, path in attempts:
    if run not in newest_runs[wf] and len(newest_runs[wf]) < NEWEST and all_jobs_of(path):
        newest_runs[wf].append(run)
current = {test for _, _, wf, run, path in attempts if run in newest_runs[wf] for _, seen in all_jobs_of(path) for test in seen}


def jobs_of(path):
    """each job's (machine build, {test: [result, ...]}), its tests those the mode counts (blocking or signal; a test gone from the tree left out)"""
    for key, seen in all_jobs_of(path):
        kept = {test: results for test, results in seen.items() if counted(test) and (mode == 'streak' or test in current)}
        if kept:
            yield key, kept


gone = sorted({test for *_, path in attempts for _, seen in all_jobs_of(path) for test in seen if counted(test)} - current)
if gone and mode != 'streak':
    print(f"# left out, no result in the newest {NEWEST} runs of any workflow (gone from the tree): {' '.join(gone)}")


def rate(pct):
    counts = defaultdict(lambda: [0, 0])   # (machine build, test): [jobs it passed in, jobs that ran it]
    jobs = defaultdict(int)
    for *_, path in attempts:
        for key, seen in jobs_of(path):
            jobs[key] += 1
            for test, results in seen.items():
                c = counts[(key, test)]
                c[0] += all(results)
                c[1] += 1
    for key in sorted(jobs):
        print(f"# {key}: {jobs[key]} jobs")
    low = sorted((100.0 * p / n, key, test, p, n) for (key, test), (p, n) in counts.items() if 100.0 * p < pct * n)
    for r, key, test, p, n in low:
        print(f"{r:5.1f} %  {p}/{n}  {key}  {test}")
    if not low:
        print(f"# no test passed in less than {pct:g} % of its jobs")


def flaky(least):
    counts = defaultdict(set)   # (machine build, test): the runs where it failed, then passed (in any job: two jobs of one run are one run)
    for *_, run, path in attempts:
        for key, seen in jobs_of(path):
            for test, results in seen.items():
                if not results[0] and results[-1]:
                    counts[(key, test)].add(run)
    hits = sorted(((-len(runs), key, test) for (key, test), runs in counts.items() if len(runs) >= least))
    for n, key, test in hits:
        print(f"{-n:3d}  {key}  {test}")
    if not hits:
        print(f"# no test failed and then passed on the retry {least} times")


def streak(least):
    streaks = {}   # (test, machine): [run attempts in a row it passed in, ended]
    for *_, path in attempts:   # the newest first
        step = {}   # (test, machine): passed in every job of this attempt (a run's release and asan jobs are one step)
        for key, seen in jobs_of(path):
            m = key.split()[0]
            for test in wanted:
                if test in seen:
                    step[(test, m)] = step.get((test, m), True) and all(seen[test])
        for k, ok in step.items():
            s = streaks.setdefault(k, [0, False])
            if s[1]:
                continue
            if ok:
                s[0] += 1
            else:
                s[1] = True
    for test in wanted:
        keys = sorted(k for t, k in streaks if t == test)
        if not keys:
            print(f"# {test}: no job ran it")
        for key in keys:
            print(f"{streaks[(test, key)][0]:3d}  {key}  {test}")
        gating = [k for k in keys if k != 'mac-intel']   # the Intel Mac runs the signal tests once a week: its streak is reported, it holds nothing back
        if {'linux', 'macos'} <= set(keys) and all(streaks[(test, k)][0] >= least for k in gating):
            print(f"ready: {test}")


{'rate': rate, 'flaky': flaky, 'streak': streak}[mode](param)
PY
