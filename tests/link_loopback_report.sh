#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/link_loopback.sh runs under set -e and pipefail: its failure report (the GATE-LOG lines of what each machine last said) must not end at a machine whose log has nothing to match
# (no mark, no net line): then the report was cut short exactly when a CI run needed it. A game that exits at once, with an empty log, makes the host such a one.
# usage: link_loopback_report.sh REPO      Exit 0 = pass.
set -u
repo=${1:?usage: link_loopback_report.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
mkdir -p "$work/build"
printf '#!/bin/sh\nexit 1\n' > "$work/build/tnfs"
chmod +x "$work/build/tnfs"
out=$(env STEP_TIMEOUT=20 RACE_TIMEOUT=20 OVERALL=30 BASE_PORT=15900 sh "$repo/tools/link_loopback.sh" "$work/build" finish "$work/out" 2>&1)
rc=$?
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: link_loopback_report: ${*%%:*}"; }
[ $rc -ne 0 ] || fail "a game that exits at once was a pass (status $rc)"
for name in host; do   # the game exits at once: the guest never starts
    printf '%s\n' "$out" | grep -q "^GATE-LOG: link_loopback finish: $name last lines none" || fail "the report has no 'last lines' line for the $name whose log is empty"
    printf '%s\n' "$out" | grep -q "^GATE-LOG: link_loopback finish: $name net lines none" || fail "the report has no 'net lines' line for the $name whose log is empty"
done
[ $failures -eq 0 ] || exit 1
echo "link_loopback_report: ok"
