#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A Candidate whose Studio tests were red is green all the same (tools/ctest_studio.sh); this reads the run's warnings and opens the issue «Studio red», or comments on the
# open one, naming the tests. The log and the issue are public: names, the run and the date only.
# usage: studio_red_issue.sh      from the environment: RUN_ID (the run's number), REPO (owner/name), RUN_URL (the run), GH (the gh command, default gh), DATE (YYYY-MM-DD, default today UTC)
# Exit 1 on a bad argument or a gh call that fails; 0 when no Studio test was red.
set -u
gh=${GH:-gh}
run=${RUN_ID:-}
case $run in '' | *[!0-9]*) echo "studio_red_issue: RUN_ID is the run's number" >&2; exit 1 ;; esac
repo=${REPO:-}
case $repo in */*) ;; *) echo "studio_red_issue: REPO is owner/name" >&2; exit 1 ;; esac
url=${RUN_URL:-}
date=${DATE:-$(date -u +%F)}
jobs=$($gh api --paginate "repos/$repo/actions/runs/$run/jobs?per_page=100" -q '.jobs[].id') || { echo "studio_red_issue: the run's jobs could not be listed" >&2; exit 1; }
names="" red=0
for job in $jobs; do
    case $job in *[!0-9]*) continue ;; esac
    notes=$($gh api "repos/$repo/check-runs/$job/annotations" -q '.[] | select(.annotation_level == "warning") | .message') || { echo "studio_red_issue: job $job's warnings could not be read" >&2; exit 1; }
    found=$(printf '%s\n' "$notes" | sed -n 's/^Studio red (holds nothing here): *//p')
    [ -z "$found" ] || red=1
    names=$(printf '%s\n%s\n' "$names" "$(printf '%s\n' "$found" | tr '|' '\n')")
done
[ "$red" -eq 1 ] || { echo "studio_red_issue: no Studio test was red"; exit 0; }
list=$(printf '%s\n' "$names" | grep -E '^[A-Za-z0-9_.-]+$' | sort -u | sed 's/^/- /')
title="Studio red"
open=$($gh issue list -R "$repo" --state open --search "\"$title\" in:title" --json number,title -q "[.[] | select(.title == \"$title\")][0].number // empty") || exit 1
case $open in '' | *[!0-9]*) open= ;; esac
body=$(printf 'Studio tests failed on %s in a Candidate run. They do not hold a release (the downloads have no Studio); they still hold a pull request and the merge queue.\n\n%s\n\nRun: %s\n' "$date" "${list:-- (no test names: the run itself failed)}" "$url")
if [ -n "$open" ]; then
    $gh issue comment "$open" -R "$repo" --body "$body" || exit 1
    echo "studio_red_issue: commented on #$open"
else
    $gh issue create -R "$repo" --title "$title" --body "$body" --label tech-debt || exit 1
    echo "studio_red_issue: opened the issue"
fi
