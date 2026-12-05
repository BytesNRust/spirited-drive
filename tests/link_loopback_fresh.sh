#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/link_loopback.sh starts every machine from a fresh player's folder: what an earlier run into the same OUT_DIR left in a machine's player folder (<out>/<name>/mods/user: config.dat keeps the last race settings, and a race
# type that is not head to head makes a link game show the standings alone, so the walks that wait for the segment results time out) is cleared, and nothing else of the out folder is touched.
# usage: link_loopback_fresh.sh REPO      Exit 0 = pass.
set -u
repo=${1:?usage: link_loopback_fresh.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
mkdir -p "$work/build"
printf '#!/bin/sh\nexit 1\n' > "$work/build/tnfs"
chmod +x "$work/build/tnfs"
out=$work/out
for name in host client; do
    mkdir -p "$out/$name/mods/user" "$out/$name/shots"
    printf 'stale\n' > "$out/$name/mods/user/config.dat"
    printf 'keep\n' > "$out/$name/shots/old.txt"
done
env STEP_TIMEOUT=20 RACE_TIMEOUT=20 OVERALL=30 BASE_PORT=15920 sh "$repo/tools/link_loopback.sh" "$work/build" finish "$out" > "$work/run.out" 2>&1
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: link_loopback_fresh: ${*%%:*}"; }
for name in host client; do
    [ ! -e "$out/$name/mods/user/config.dat" ] || fail "$name: the player folder of an earlier run was kept (config.dat is still there)"
    [ -f "$out/$name/shots/old.txt" ] || fail "$name: a file outside the player folder was removed"
done
[ $failures -eq 0 ] || exit 1
echo "link_loopback_fresh: ok"
