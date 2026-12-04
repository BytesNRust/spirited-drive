#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The name the CI scripts use for something: the value of KEY in tests/ci/workflows.txt (a workflow's file, a run's title), so a rename touches that table.
# usage: ci_name.sh KEY      from the environment: CI_NAMES (another table than the repository's)
# Exit 0 with the value on the output, 1 when the table has no such key (nothing on the output), 2 when there is no table or no key given.
set -u
key=${1:-}
[ -n "$key" ] || { echo "ci_name: give a key" >&2; exit 2; }
table=${CI_NAMES:-$(dirname "$0")/../tests/ci/workflows.txt}
[ -f "$table" ] || { echo "ci_name: no table $table" >&2; exit 2; }
value=$(awk -v k="$key" '$1 == k { sub(/^[^ \t]+[ \t]+/, ""); print; found = 1; exit } END { exit !found }' "$table") ||
    { echo "ci_name: no $key in $table" >&2; exit 1; }
printf '%s\n' "$value"
