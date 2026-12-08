#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Has the Nightly (nightly.yml) another run on this day (UTC)? GitHub delivers the schedule hours late (4-13 h seen), so a night
# started by hand before it would otherwise run twice: nightly.yml's plan asks this on a scheduled run, and does nothing on a yes.
# A green run counts, and one still running; a red or cancelled one does not (the late night then runs). Only main's runs count: a night by hand on another branch does not test main.
# usage: nightly_ran_today.sh RUN_ID [DAY]   RUN_ID: this run (not counted); DAY: YYYY-MM-DD, today (UTC) by default
#        GH: the gh command (tests/gate_nightly_same_day.sh)
# Exit 0 yes, 1 no, 2 not known (gh failed, or no run id given).
set -u
gh=${GH:-gh}
me=${1:-}
day=${2:-$(date -u +%Y-%m-%d)}
case $me in '' | *[!0-9]*) echo "nightly_ran_today: give this run's id" >&2; exit 2 ;; esac
case $day in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "nightly_ran_today: the day is YYYY-MM-DD" >&2; exit 2 ;; esac
wf=$(sh "$(dirname "$0")/ci_name.sh" nightly_workflow) || { echo "nightly_ran_today: the Nightly's name (tests/ci/workflows.txt) is not known" >&2; exit 2; }
# one line a run: id, created (2026-12-08T11:19:46Z), conclusion (empty while it runs)
runs=$("$gh" run list -w "$wf" --branch main -L 20 --json databaseId,createdAt,conclusion -q '.[] | "\(.databaseId) \(.createdAt) \(.conclusion)"') ||
    { echo "nightly_ran_today: the Nightly's runs could not be listed" >&2; exit 2; }
printf '%s\n' "$runs" | awk -v me="$me" -v day="$day" '
    $1 != me && substr($2, 1, 10) == day && ($3 == "" || $3 == "success") { found = 1 }
    END { exit !found }'
