#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The night's full Gate on main went red: an issue says so (a comment on the open one when there is one: a second red run before the first is fixed must not make a second issue).
# The culprit is among the commits between the last green run and this one, so the issue lists them (subjects only). Nothing of any test's output is here: the issue is public, and so is the log.
# KIND=nightly: the Nightly (nightly.yml, the orchestrator: Validate, the full Gate and Nightly Checks); the issue is "The nightly is red on <date>"; the last green run is the latest
# successful nightly.yml run on main (NIGHTLY_WORKFLOW names another file); the failed jobs listed are the run's own, called workflows' jobs included.
# KIND=signal: the Nightly's jobs signal (the tests labelled signal, which hold nothing; Linux and both Macs); the issue is "The signal tests are red on <date>"; no last green run is looked up
#              (the jobs' red does not turn their run red), so the latest commits are listed; RED_MACHINES (default linux) names the red ones, in the issue and in a comment on the open one.
# KIND=night (the default): the night's full Gate (gate.yml, the run named "Gate · full"); the issue is "The night's full Gate is red on <date>", names the failed jobs (their names only) and says who assigns it.
# usage: red_issue.sh      from the environment: SHA (the red commit, whole), RUN_URL (the red run), GH (the gh command, default gh), REPO (owner/name, for gh's -R),
#                          KIND (RED_MACHINES for signal), and for the night: RUN_ID (the run's number, to list its failed jobs) and DATE (YYYY-MM-DD, default today UTC)
set -u
gh=${GH:-gh}
kind=${KIND:-night}
sha=${SHA:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "red_issue: no commit given" >&2; exit 1; }
url=${RUN_URL:-}
repo_args=
[ -z "${REPO:-}" ] || repo_args="-R $REPO"
short=$(printf '%s' "$sha" | cut -c1-8)
case $kind in
night)
    date=${DATE:-$(date -u +%F)}
    case $date in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "red_issue: DATE is YYYY-MM-DD" >&2; exit 1 ;; esac
    prefix="The night's full Gate is red"
    what="The night's full Gate (leaks, both Macs with the menus, the packages)"
    title="$prefix on $date"
    last=$($gh run list $repo_args -w gate.yml --branch main --status success -L 50 --json headSha,displayTitle -q '[.[] | select(.displayTitle == "Gate · full")][0].headSha // empty' 2> /dev/null)
    ;;
nightly)
    date=${DATE:-$(date -u +%F)}
    case $date in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "red_issue: DATE is YYYY-MM-DD" >&2; exit 1 ;; esac
    prefix="The nightly is red"
    what="The nightly (the macOS and Windows tests, the full Gate and Nightly Checks)"
    title="$prefix on $date"
    last=$($gh run list $repo_args -w "${NIGHTLY_WORKFLOW:-nightly.yml}" --branch main --status success -L 1 --json headSha -q '.[0].headSha // empty' 2> /dev/null)
    ;;
signal)
    date=${DATE:-$(date -u +%F)}
    case $date in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "red_issue: DATE is YYYY-MM-DD" >&2; exit 1 ;; esac
    prefix="The signal tests are red"
    what="The Nightly's signal tests (several games at once, the wall clock: they hold no merge and no release)"
    title="$prefix on $date"
    last=
    ;;
*) echo "red_issue: KIND is night, nightly or signal" >&2; exit 1 ;;
esac
case $last in *[!0-9a-f]*) last= ;; esac
if [ ${#last} -eq 40 ]; then
    between=$(git log --format='%h %s' "$last..$sha" 2> /dev/null | head -20)
    since="The last green run on main was $(printf '%s' "$last" | cut -c1-8). The commits since, among which the culprit is:"
else
    between=$(git log --format='%h %s' -n 5 "$sha" 2> /dev/null)
    since="No earlier green run is known. The latest commits:"
fi
jobs=
case ${RUN_ID:-} in
'' | *[!0-9]*) ;;
*) jobs=$($gh run view "$RUN_ID" $repo_args --json jobs -q '.jobs[] | select(.conclusion == "failure" or .conclusion == "cancelled") | "- " + .name + (if .conclusion == "cancelled" then " (cancelled)" else "" end)' 2> /dev/null | head -30) ;;
esac
if [ "$kind" = signal ]; then   # the red machines' jobs (RED_MACHINES: linux, macos, mac-intel; set by nightly.yml's signal-issue); a word that is no machine's is dropped
    jobs=
    for m in ${RED_MACHINES:-linux}; do
        case $m in linux | macos | mac-intel) jobs="${jobs:+$jobs
}- nightly · signal · $m" ;; esac
    done
fi
[ -n "$jobs" ] || jobs="(the failed jobs could not be listed: see the run)"
hold="A red night does not hold the queue; it has to be understood before the next release."
[ "$kind" != signal ] || hold="A red signal run holds neither the queue nor a release; a test that is red night after night is looked at."
body=$(printf "%s failed on main at %s.\n\nRun: %s\n\nFailed jobs (names only; a cancelled one, usually a Mac that was never given a runner, says so; the log shows test names and results, no test output):\n%s\n\n%s\n\n%s\n\n%s owner: the maintainers assign\n" "$what" "$short" "$url" "$jobs" "$since" "$between" "$hold")
open=$($gh issue list $repo_args --state open --search "$prefix in:title" --json number,title -q "[.[] | select(.title | startswith(\"$prefix\"))][0].number // empty" 2> /dev/null)
case $open in '' | *[!0-9]*) open= ;; esac
if [ -n "$open" ]; then
    more=
    [ "$kind" != signal ] || more=" Red:$(printf '%s' "$jobs" | sed 's/^- / /' | paste -s -d ',' -)."
    $gh issue comment "$open" $repo_args --body "Still red, now at $short.$more Run: $url" || exit 1
    echo "red_issue: commented on #$open"
else
    $gh issue create $repo_args --title "$title" --body "$body" --label tech-debt || exit 1
    echo "red_issue: opened an issue"
fi
