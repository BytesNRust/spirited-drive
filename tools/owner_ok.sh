#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The check "owner-ok" (the job owner ok of pr.yml and queue.yml): a pull request that carries the label needs-owner is held. Every agent and the owner use one GitHub account, so GitHub cannot say who approved:
# the owner's OK is the absence of the label, which only the owner takes off (a team rule, not something GitHub enforces). The label is read live from GitHub, not from the event:
# a run that ends late cannot report an older label set. A label that cannot be read holds the PR (never passed on a doubt). In the merge queue (merge_group) the check only reports:
# the PR was checked when it entered the queue, and a label put on after that does not pull it out (take it out of the queue by hand).
# usage: owner_ok.sh      from the environment: EVENT (github.event_name), PR (the pull request's number), GITHUB_REPOSITORY, GH_TOKEN, LABEL (default needs-owner); GH is the gh command
set -u
gh=${GH:-gh}
label=${LABEL:-needs-owner}
if [ "${EVENT:-}" = merge_group ]; then
    echo "owner_ok: in the queue: the label was checked when the pull request entered"
    exit 0
fi
case ${PR:-} in ''|*[!0-9]*) echo "::error::owner_ok: no pull request number ('${PR:-}')"; exit 1 ;; esac
labels=$("$gh" api "repos/${GITHUB_REPOSITORY:?}/issues/$PR/labels" --paginate --jq '.[].name') || {
    echo "::error::owner_ok: cannot read the labels of #$PR: it is held"
    exit 1
}
if printf '%s\n' "$labels" | grep -qxF -- "$label"; then
    echo "::error::owner_ok: #$PR carries $label: it waits for the owner, who takes the label off"
    exit 1
fi
echo "owner_ok: #$PR does not carry $label"
