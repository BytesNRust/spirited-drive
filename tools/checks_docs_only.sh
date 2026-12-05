#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Is a pull request a docs-only change, as a line for GITHUB_OUTPUT: docs_only=true or docs_only=false (checks.yml's job "changes"). Docs-only means every file the pull request changes is
# a *.md file or under docs/ or notes/: what the push trigger's paths-ignore leaves out. The three required Checks jobs (linux, macos, windows) then skip, and a skipped job counts as passed
# for a required check; a pull request with paths-ignore would not report them at all, and the queue would not take it. Anything else is false: a run that is not a pull request (the merge
# queue's group, by hand), no file list, an empty list, a list that cannot be read. A doubt runs the Checks.
# usage: checks_docs_only.sh      from the environment: EVENT (github.event_name), PR (the pull request's number), GITHUB_REPOSITORY, GH_TOKEN; GH is the gh command
set -u
. "$(dirname "$0")/docs_path.sh"
gh=${GH:-gh}
say() { printf 'docs_only=%s\n' "$1"; exit 0; }
[ "${EVENT:-}" = pull_request ] || say false
case ${PR:-} in ''|*[!0-9]*) say false ;; esac
files=$("$gh" api "repos/${GITHUB_REPOSITORY:?}/pulls/$PR/files" --paginate --jq '.[] | .filename, (.previous_filename // empty)') || say false
[ -n "$files" ] || say false
printf '%s\n' "$files" | while IFS= read -r f; do
    docs_path "$f" || exit 1
done && say true
say false
