#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The tests the queue skips (tests/ci/queue-skip-macos-asan.txt: a ctest name a line, '#' lines are notes): the long net_* loopback scripts, which wait on the clock of a loaded runner.
# gate.yml leaves them out of the Linux shards of a queue group, and Validate out of its macOS shards unless `slow`; the nightly full Gate runs them all. This prints ctest's -E regex for them (nothing when the list
# has none) and writes the costs tools/ci_shards.py balances the shards with, less those tests, so the shards stay even.
# usage: ci_queue_skip.sh LIST COSTS COSTS_OUT      Exit 1 on a bad argument or a name that is not a plain test name.
set -u
usage="usage: ci_queue_skip.sh LIST COSTS COSTS_OUT"
list=${1:?$usage}
costs=${2:?$usage}
out=${3:?$usage}
[ -f "$list" ] && [ -f "$costs" ] || { echo "ci_queue_skip: no $list or $costs" >&2; exit 1; }
names=$(grep -v '^[[:space:]]*#' "$list" | grep -v '^[[:space:]]*$')
if printf '%s\n' "$names" | grep -v '^[A-Za-z0-9_]*$' | grep -q .; then
    echo "ci_queue_skip: a line of $list is not a plain test name" >&2
    exit 1
fi
if [ -z "$names" ]; then
    cp "$costs" "$out"
    exit 0
fi
printf '%s\n' "$names" > "$out.names"
awk 'NR == FNR { skip[$1] = 1; next } /^#/ || !($2 in skip)' "$out.names" "$costs" > "$out"
rm -f "$out.names"
printf '^(%s)$\n' "$(printf '%s\n' "$names" | tr '\n' '|' | sed 's/|$//')"
