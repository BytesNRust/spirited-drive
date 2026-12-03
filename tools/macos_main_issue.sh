#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# macos-main.yml went red on a main commit: an issue says so (a comment on the open one when there is one: a second red commit before the first is fixed must not make a second issue).
# The culprit is among the commits between the last green run of that workflow on main and this one, so the issue lists them (subjects only). Nothing of any test's output is here:
# the issue is public, and so is the log.
# usage: macos_main_issue.sh      from the environment: SHA (the red commit, whole), RUN_URL (the red run), GH (the gh command, default gh), REPO (owner/name, for gh's -R)
set -u
gh=${GH:-gh}
sha=${SHA:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "macos_main_issue: no commit given" >&2; exit 1; }
url=${RUN_URL:-}
repo_args=
[ -z "${REPO:-}" ] || repo_args="-R $REPO"
short=$(printf '%s' "$sha" | cut -c1-8)
title="macOS on main is red at $short"
last=$($gh run list $repo_args -w macos-main.yml --branch main --status success -L 1 --json headSha -q '.[0].headSha // empty' 2> /dev/null)
case $last in *[!0-9a-f]*) last= ;; esac
if [ ${#last} -eq 40 ]; then
    between=$(git log --format='%h %s' "$last..$sha" 2> /dev/null | head -20)
    since="The last green run on main was $(printf '%s' "$last" | cut -c1-8). The commits since, among which the culprit is:"
else
    between=$(git log --format='%h %s' -n 5 "$sha" 2> /dev/null)
    since="No earlier green run is known. The latest commits:"
fi
body=$(printf 'The macOS jobs (release and ASan/UBSan, with the CD data) failed on main at %s.\n\nRun: %s\n\n%s\n\n%s\n\nA red commit is not releasable (release.yml asks for this workflow). The fix or the revert goes first in the queue.\n' "$short" "$url" "$since" "$between")
open=$($gh issue list $repo_args --state open --search 'macOS on main is red in:title' --json number,title -q '[.[] | select(.title | startswith("macOS on main is red"))][0].number // empty' 2> /dev/null)
case $open in '' | *[!0-9]*) open= ;; esac
if [ -n "$open" ]; then
    $gh issue comment "$open" $repo_args --body "Still red, now at $short. Run: $url" || exit 1
    echo "macos_main_issue: commented on #$open"
else
    $gh issue create $repo_args --title "$title" --body "$body" || exit 1
    echo "macos_main_issue: opened an issue"
fi
