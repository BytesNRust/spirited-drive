#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/link_loopback.sh joinafter: the late guest (client2) reaches Control Central, and the host, its walk done, then quits: its goodbye can reach the late guest before
# the run stops it, depending on the load, and the late guest is then told the game closed (mark:net_back=closed), as lastguest allows. That is a pass; any other way back
# for the late guest, a late guest that never reached Control Central, or any way back for the host or the guest that raced, is not.
# Fake games write the logs of such a run and exit.
# usage: link_loopback_joinafter.sh REPO      Exit 0 = pass.
set -u
repo=${1:?usage: link_loopback_joinafter.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
mkdir -p "$work/build" "$work/tools"
# a stand-in timeout runs the fake game: the macOS runners have no timeout command, and without one the game never started (status 127, Build Test 47872189077)
printf '#!/bin/sh\n# timeout -k K DURATION COMMAND...: the fake game ends at once\nshift 3\nexec "$@"\n' > "$work/tools/timeout"
chmod +x "$work/tools/timeout"
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: link_loopback_joinafter: ${*%%:*}"; }
# fake LATE_LINES CLIENT_LINES -> a fake game: each machine (named by its --user folder) prints its lines and exits 0
fake() {
    {
        printf '#!/bin/sh\n'
        printf 'name=$(basename "$(dirname "$(dirname "$2")")")\n'
        printf 'standings="race over (1): 1.Player 2.F512TR"\n'
        printf 'case $name in\n'
        printf 'host) printf "%%s\\n" mark:game_hosted mark:joined=1 mark:race_over "$standings" mark:race_over "$standings" mark:race_over "$standings" mark:net_reopen mark:joined=2 ;;\n'
        printf 'client) printf "%%s\\n" mark:race_over "$standings" mark:race_over "$standings" mark:race_over "$standings" %s ;;\n' "$2"
        printf 'client2) printf "%%s\\n" %s ;;\n' "$1"
        printf 'esac\nexit 0\n'
    } > "$work/build/tnfs"
    chmod +x "$work/build/tnfs"
}
# run LATE_LINES [CLIENT_LINES] -> the run's status
run() {
    fake "$1" "${2:-}"
    rm -rf "$work/out"
    env PATH="$work/tools:$PATH" STEP_TIMEOUT=10 RACE_TIMEOUT=10 OVERALL=30 BASE_PORT=15950 sh "$repo/tools/link_loopback.sh" "$work/build" joinafter "$work/out" > "$work/run.out" 2>&1
}
run "mark:screen=central" || fail "late guest in Control Central: failed ($(grep -a 'FAIL' "$work/run.out" | head -2 | tr '\n' ' '))"
run "mark:screen=central mark:net_back=closed" || fail "late guest told the host closed after Control Central: failed ($(grep -a 'FAIL' "$work/run.out" | head -2 | tr '\n' ' '))"
run "mark:screen=central mark:net_back=lost" && fail "late guest sent back another way (lost): passed"
run "mark:screen=central mark:net_back=closed mark:net_back=closed" && fail "late guest told twice: passed"
run "mark:net_back=closed" && fail "late guest never in Control Central: passed"
run "mark:screen=central" "mark:net_back=closed" && fail "the guest that raced told the host closed: passed"
[ $failures -eq 0 ] || exit 1
echo "link_loopback_joinafter: ok"
