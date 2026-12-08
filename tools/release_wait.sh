#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Waits while a release (release.yml) is queued or in progress, so that Candidate's Validate (candidate.yml) does not take the Macs from the signed macOS build. main-macos.yml skips its cache
# builds then; Candidate cannot skip: a skipped Validate would leave the Candidate run green, and tools/gate_release_green.sh would count a macOS that never ran. So it waits, and gives up red.
# A release run counts as main-macos.yml's look counts it: queued or in progress, and started in the last 2 hours (a run waiting at the release environment's approval holds no Mac and can wait
# for days; a hung one stops counting), so the wait ends within about 2 hours. A failed look counts as no release, as in main-macos.yml: Validate then runs.
# usage: release_wait.sh      from the environment: REPO (owner/name); GH the gh command; POLL seconds between looks (60); LIMIT seconds before it gives up (9000)
# Exit 0 no release is running (Validate may start), 1 it waited LIMIT seconds and a release still runs.
set -u
gh=${GH:-gh}
repo=${REPO:?release_wait: REPO (owner/name) is not set}
poll=${POLL:-60}
limit=${LIMIT:-9000}
release_wf=$(sh "$(dirname "$0")/ci_name.sh" release_workflow) || { echo "release_wait: the release workflow's name is not known (tests/ci/workflows.txt)" >&2; exit 1; }
filter='[.[] | select((.status == "queued" or .status == "in_progress") and ((now - (.createdAt | fromdateiso8601)) < 7200))] | length'
waited=0
while :; do
    n=$("$gh" run list --repo "$repo" --workflow "$release_wf" --limit 20 --json status,createdAt --jq "$filter") || n=0
    case $n in '' | *[!0-9]*) n=0 ;; esac
    if [ "$n" -eq 0 ]; then
        echo "release_wait: no release queued or in progress (waited ${waited} s)"
        exit 0
    fi
    if [ "$waited" -ge "$limit" ]; then
        echo "::error::release_wait: a release is still queued or in progress after ${waited} s: Validate did not run, so this Candidate is red"
        exit 1
    fi
    echo "release_wait: $n release run(s) queued or in progress: the Macs are the release's; next look in ${poll} s"
    sleep "$poll"
    waited=$((waited + poll))
done
