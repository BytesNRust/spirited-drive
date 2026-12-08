#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Has another Nightly (nightly.yml) of this day (UTC) run the signal tests on the Intel Mac? Sunday's scheduled night runs them (tools/signal_macs.sh), and GitHub
# delivers the schedule hours late, so after a night by hand with `intel` the Intel Mac would run them twice the same day: nightly.yml's plan asks this on a scheduled night.
# The Intel job counts when it ran, green or red (a red one opened its issue), or is still to end; a cancelled or skipped one does not. Only main's runs count, as in tools/nightly_ran_today.sh.
# usage: intel_ran_today.sh RUN_ID [DAY]   RUN_ID: this run (not counted); DAY: YYYY-MM-DD, today (UTC) by default
#        GH: the gh command (tests/gate_nightly_same_day.sh)
# Exit 0 yes, 1 no, 2 not known (gh failed, or no run id given).
set -u
gh=${GH:-gh}
me=${1:-}
day=${2:-$(date -u +%Y-%m-%d)}
case $me in '' | *[!0-9]*) echo "intel_ran_today: give this run's id" >&2; exit 2 ;; esac
case $day in [0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]) ;; *) echo "intel_ran_today: the day is YYYY-MM-DD" >&2; exit 2 ;; esac
dir=$(dirname "$0")
wf=$(sh "$dir/ci_name.sh" nightly_workflow) && job=$(sh "$dir/ci_name.sh" nightly_intel_job) ||
    { echo "intel_ran_today: the Nightly's names (tests/ci/workflows.txt) are not known" >&2; exit 2; }
# the day's other runs, one id a line
ids=$("$gh" run list -w "$wf" --branch main -L 20 --json databaseId,createdAt -q '.[] | "\(.databaseId) \(.createdAt)"') ||
    { echo "intel_ran_today: the Nightly's runs could not be listed" >&2; exit 2; }
ids=$(printf '%s\n' "$ids" | awk -v me="$me" -v day="$day" '$1 != me && substr($2, 1, 10) == day { print $1 }')
for id in $ids; do
    # one line a job: its conclusion (empty while it runs or waits), a tab, its name
    jobs=$("$gh" run view "$id" --json jobs -q '.jobs[] | "\(.conclusion)\t\(.name)"') ||
        { echo "intel_ran_today: the jobs of run $id could not be listed" >&2; exit 2; }
    printf '%s\n' "$jobs" | awk -F '\t' -v job="$job" '$2 == job && ($1 == "" || $1 == "success" || $1 == "failure") { f = 1 } END { exit !f }' && exit 0
done
exit 1
