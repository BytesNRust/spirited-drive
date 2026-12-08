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
mkdir -p "$work/tools"
# a stand-in timeout runs the fake game: the macOS runners have no timeout command, and without one the game never started (status 127, Build Test 47872189077)
printf '#!/bin/sh\n# timeout -k K DURATION COMMAND...: the fake game ends at once\nshift 3\nexec "$@"\n' > "$work/tools/timeout"
chmod +x "$work/tools/timeout"
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: link_loopback_joinafter: ${*%%:*}"; }
# fake DIR LATE_LINES CLIENT_LINES -> a fake game in DIR/build: each machine (named by its --user folder) prints its lines and exits 0
fake() {
    {
        printf '#!/bin/sh\n'
        printf 'name=$(basename "$(dirname "$(dirname "$2")")")\n'
        printf 'standings="race over (1): 1.Player 2.F512TR"\n'
        printf 'case $name in\n'
        printf 'host) printf "%%s\\n" mark:game_hosted mark:joined=1 mark:race_over "$standings" mark:race_over "$standings" mark:race_over "$standings" mark:net_reopen mark:joined=2 ;;\n'
        printf 'client) printf "%%s\\n" mark:race_over "$standings" mark:race_over "$standings" mark:race_over "$standings" %s ;;\n' "$3"
        printf 'client2) printf "%%s\\n" %s ;;\n' "$2"
        printf 'esac\nexit 0\n'
    } > "$1/build/tnfs"
    chmod +x "$1/build/tnfs"
}
# start N LATE_LINES [CLIENT_LINES]: run N in its own folder, in the background, so the six runs (10 to 20 s each, mostly the run's 2 s polls) overlap;
# each asks from its own BASE_PORT and claims its ports, so none takes another's. Its status goes to $work/N/rc.
# OVERALL bounds the last wait: the fake games have written every line before it, so a run that is to pass does at its first look, and one that
# is to fail (the late guest never in Control Central) gives up after 10 s instead of 30
start() {
    d="$work/$1"
    mkdir -p "$d/build"
    fake "$d" "$2" "${3:-}"
    ( env PATH="$work/tools:$PATH" STEP_TIMEOUT=10 RACE_TIMEOUT=10 OVERALL=10 BASE_PORT=$((15950 + 20 * $1)) sh "$repo/tools/link_loopback.sh" "$d/build" joinafter "$d/out" > "$d/run.out" 2>&1
      echo $? > "$d/rc" ) &
}
passed() { [ "$(cat "$work/$1/rc")" = 0 ]; }
why() { grep -a 'FAIL' "$work/$1/run.out" | head -2 | tr '\n' ' '; }
start 1 "mark:screen=central"
start 2 "mark:screen=central mark:net_back=closed"
start 3 "mark:screen=central mark:net_back=lost"
start 4 "mark:screen=central mark:net_back=closed mark:net_back=closed"
start 5 "mark:net_back=closed"
start 6 "mark:screen=central" "mark:net_back=closed"
wait
passed 1 || fail "late guest in Control Central: failed ($(why 1))"
passed 2 || fail "late guest told the host closed after Control Central: failed ($(why 2))"
passed 3 && fail "late guest sent back another way (lost): passed"
passed 4 && fail "late guest told twice: passed"
passed 5 && fail "late guest never in Control Central: passed"
passed 6 && fail "the guest that raced told the host closed: passed"
[ $failures -eq 0 ] || exit 1
echo "link_loopback_joinafter: ok"
