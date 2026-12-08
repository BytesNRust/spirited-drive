#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# How often each test passes in CI, per machine and build: reads ctest's own lines ("Test #N: name ... Passed") in the job logs of the last RUNS
# finished runs (green or red; cancelled ones are left out) of the Queue, the Nightly and Validate, every attempt of each (a re-run's first try
# counts), and lists the tests that passed in less than PERCENT % of the jobs that ran them, the worst first:
#   RATE %  PASSED/JOBS  MACHINE BUILD  TEST        (MACHINE: linux, macos, mac-intel or windows; BUILD: asan for the sanitizer jobs, release for the others)
# A test that failed and then passed on ctest_retry_once.sh's retry counts as failed in that job. A Queue run's red can be its pull request's own.
# The logs are kept in PASS_RATE_CACHE (default ~/.cache/spirited-drive/pass-rate; a finished run's logs never change, so each is fetched once;
# kept 30 days). GH: the gh command (tests/test_pass_rate.sh).
# usage: test_pass_rate.sh [RUNS [PERCENT]]   (default 20 runs of each workflow, 98 %)
# Exit 0 (the list may be empty), 2 when the runs could not be listed.
set -u
gh=${GH:-gh}
runs=${1:-20}
pct=${2:-98}
case $runs in '' | *[!0-9]* | 0) echo "usage: test_pass_rate.sh [RUNS [PERCENT]]" >&2; exit 2 ;; esac
case $pct in '' | *[!0-9]*) echo "usage: test_pass_rate.sh [RUNS [PERCENT]]" >&2; exit 2 ;; esac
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
    "$gh" run list -w "$wf" -L "$runs" --status completed --json databaseId,attempt,conclusion \
        -q '.[] | select(.conclusion == "success" or .conclusion == "failure") | "\(.databaseId) \(.attempt)"' > "$listed" ||
        { echo "test_pass_rate: the runs of $wf could not be listed" >&2; exit 2; }
    while read -r id attempts; do
        case $id$attempts in '' | *[!0-9]*) echo "test_pass_rate: $wf: an answer that is no run: $id $attempts" >&2; exit 2 ;; esac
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
            [ -s "$zip" ] && echo "$zip" >> "$list"
            a=$((a + 1))
        done
    done < "$listed"
done

python3 -I - "$pct" "$list" <<'PY'
import re, sys, zipfile
from collections import defaultdict

pct = float(sys.argv[1])
files = open(sys.argv[2]).read().split()
result = re.compile(r'Test +#\d+: (\S+?)(?: \.+)? *(?:\*\*\*)?(Passed|Failed|Timeout|Exception)\b')


def machine(job):
    """the job's machine and build from its name ("linux · sanitizers + CD · 1/8", "validate · mac · tests + CD (1)"), None for one that is neither"""
    job = job.lower()
    build = 'asan' if 'sanitizer' in job else 'release'
    for word, m in (('windows', 'windows'), ('intel', 'mac-intel'), ('mac', 'macos'), ('linux', 'linux')):
        if word in job:
            return m + ' ' + build
    return None


counts = defaultdict(lambda: [0, 0])   # (machine build, test): [jobs it passed in, jobs that ran it]
jobs = defaultdict(int)
for f in files:
    try:
        z = zipfile.ZipFile(f)
    except (OSError, zipfile.BadZipFile):
        print(f"test_pass_rate: {f} is not a zip: left out", file=sys.stderr)
        continue
    for name in z.namelist():
        if '/' in name or not name.endswith('.txt'):   # a job's whole log; its steps' logs are in its folder
            continue
        key = machine(name)
        if key is None:
            continue
        passed = {}
        for line in z.read(name).decode('utf-8', 'replace').splitlines():
            m = result.search(line)
            if m:
                passed[m.group(1)] = passed.get(m.group(1), True) and m.group(2) == 'Passed'
        if not passed:
            continue
        jobs[key] += 1
        for test, ok in passed.items():
            c = counts[(key, test)]
            c[0] += ok
            c[1] += 1

for key in sorted(jobs):
    print(f"# {key}: {jobs[key]} jobs")
low = sorted((100.0 * p / n, key, test, p, n) for (key, test), (p, n) in counts.items() if 100.0 * p < pct * n)
for rate, key, test, p, n in low:
    print(f"{rate:5.1f} %  {p}/{n}  {key}  {test}")
if not low:
    print(f"# no test passed in less than {pct:g} % of its jobs")
PY
