#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The costs tools/ci_shards.py balances the shards with, less the tests labelled `slow`: a run that leaves them out (ctest -LE slow) must not count them, or its shards would be uneven.
# The names come on the standard input, as `ctest -N -L slow` prints them ("  Test #12: name"); the costs file is copied with their lines left out ('#' lines kept).
# usage: ci_slow_costs.sh COSTS COSTS_OUT < ctest -N -L slow output      Exit 1 on a bad argument.
set -u
usage="usage: ci_slow_costs.sh COSTS COSTS_OUT"
costs=${1:?$usage}
out=${2:?$usage}
[ -f "$costs" ] || { echo "ci_slow_costs: no $costs" >&2; exit 1; }
names=$(sed -n 's/^ *Test *#[0-9]*: *\([A-Za-z0-9_.-]*\) *$/\1/p')
printf '%s\n' "$names" > "$out.names"
awk 'NR == FNR { skip[$1] = 1; next } /^#/ || !($2 in skip)' "$out.names" "$costs" > "$out"
rm -f "$out.names"
