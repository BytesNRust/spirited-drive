#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The job `result` of pr.yml, the check main requires: green only when every job that had to run on this event ran green. A skip is right only where the workflow means it:
# a docs-only pull request skips linux and windows (job changes said so) and runs the docs tests instead (job docs, which every other run skips), a push to a branch skips windows (a push to main is Build cache's, main.yml), and owner ok runs on a pull request only. Any other skip, a failure
# or a cancel is red: a skipped job never passes for a green one.
# A call with linux_only (Candidate, whose Validate tests Windows) skips windows too.
# usage: pr_result.sh      from the environment: EVENT (github.event_name), LINUX_ONLY (the call's input: true or empty), CHANGES, LINUX, WINDOWS, DOCS, OWNER_OK (the jobs' results), DOCS_ONLY (changes' output)
set -u
bad=0
need() {   # need JOB RESULT WANT: RESULT must be WANT
    if [ "$2" != "$3" ]; then
        echo "::error::pr_result: $1 is '$2', it had to be '$3'"
        bad=1
    fi
}
need changes "${CHANGES:-}" success
if [ "${DOCS_ONLY:-}" = true ] && [ "${EVENT:-}" = pull_request ]; then
    # fail closed, as the jobs' own conditions: docs only is believed only when changes succeeded (checked above)
    lin=skipped win=skipped doc=success
else
    lin=success
    doc=skipped
    win=skipped
    if [ "${EVENT:-}" != push ] && [ "${LINUX_ONLY:-}" != true ]; then win=success; fi
fi
need linux "${LINUX:-}" "$lin"
need windows "${WINDOWS:-}" "$win"
need docs "${DOCS:-}" "$doc"
own=skipped
[ "${EVENT:-}" != pull_request ] || own=success
need owner-ok "${OWNER_OK:-}" "$own"
[ "$bad" -eq 0 ] && echo "pr_result: every job that had to run passed"
exit "$bad"
