#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A test that passed on its second try (tools/ctest_retry_once.sh, release builds) is accepted only together with its issue: this reads a run's jobs' warnings, finds the
# "passed on the second try" ones and opens the issue «flaky: <test>» for each test named, or comments on the open one. Two of those within 7 days move the test to the label
# signal (a maintainer's pull request, its line in tests/ci/flaky.txt). The issue names the test, the run and the date only: the log and the issue are public.
# usage: flaky_issue.sh      from the environment: RUN_ID (the run's number), REPO (owner/name), RUN_URL (the run), GH (the gh command, default gh), DATE (YYYY-MM-DD, default today UTC)
# Exit 1 on a bad argument or a gh call that fails; 0 when no test passed on a second try.
set -u
gh=${GH:-gh}
run=${RUN_ID:-}
case $run in '' | *[!0-9]*) echo "flaky_issue: RUN_ID is the run's number" >&2; exit 1 ;; esac
repo=${REPO:-}
case $repo in */*) ;; *) echo "flaky_issue: REPO is owner/name" >&2; exit 1 ;; esac
url=${RUN_URL:-}
date=${DATE:-$(date -u +%F)}
case $date in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "flaky_issue: DATE is YYYY-MM-DD" >&2; exit 1 ;; esac
jobs=$($gh api --paginate "repos/$repo/actions/runs/$run/jobs?per_page=100" -q '.jobs[].id') || { echo "flaky_issue: the run's jobs could not be listed" >&2; exit 1; }
names=""
for job in $jobs; do
    case $job in *[!0-9]*) continue ;; esac
    notes=$($gh api "repos/$repo/check-runs/$job/annotations" -q '.[] | select(.annotation_level == "warning") | .message') || { echo "flaky_issue: job $job's warnings could not be read" >&2; exit 1; }
    found=$(printf '%s\n' "$notes" | sed -n 's/^passed on the second try ([^)]*): *//p' | tr '|' '\n')
    names=$(printf '%s\n%s\n' "$names" "$found")
done
names=$(printf '%s\n' "$names" | grep -E '^[A-Za-z0-9_.-]+$' | sort -u)
[ -n "$names" ] || { echo "flaky_issue: no test passed on a second try"; exit 0; }
for name in $names; do
    title="flaky: $name"
    open=$($gh issue list -R "$repo" --state open --search "\"$title\" in:title" --json number,title -q "[.[] | select(.title == \"$title\")][0].number // empty") || exit 1
    case $open in '' | *[!0-9]*) open= ;; esac
    if [ -n "$open" ]; then
        $gh issue comment "$open" -R "$repo" --body "Passed on the second try again on $date. Run: $url" || exit 1
        echo "flaky_issue: commented on #$open ($name)"
    else
        body=$(printf '%s failed and passed on its second try on %s (a release build in CI).\n\nRun: %s\n\nA pass on the second try is accepted only together with this issue. Two of them within 7 days move the test to the label signal (a maintainer'"'"'s pull request, with its line in tests/ci/flaky.txt); it blocks again once it has passed its probation runs. The log shows test names and results only.\n\nowner: the maintainers assign\n' "$name" "$date" "$url")
        $gh issue create -R "$repo" --title "$title" --body "$body" --label tech-debt || exit 1
        echo "flaky_issue: opened an issue ($name)"
    fi
done
