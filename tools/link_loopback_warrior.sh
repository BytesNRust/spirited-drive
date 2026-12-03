#!/usr/bin/env bash
# The three cases of link_loopback.sh's warrior mode, one after the other (by hand, or a nightly): the host's Warrior off (ctest net_warrior_host_off), on, and a Stock host.
# usage: tools/link_loopback_warrior.sh BUILD_DIR [OUT_DIR]   (a race under ASan takes 15 to 20 minutes a case on a loaded machine)
set -eu
cd "$(dirname "$0")/.."
build=${1:?usage: link_loopback_warrior.sh BUILD_DIR [OUT_DIR]}
out=${2:-$build/warrior_cases}
mkdir -p "$out"
export TNFS_NO_SEND=1
fail=0
run_case() {  # name, then VAR=value for the case
    local name=$1
    shift
    if env WARRIOR_WAIT=15000 STEP_TIMEOUT=300 RACE_TIMEOUT=1200 "$@" tools/link_loopback.sh "$build" warrior "$out/$name" > "$out/$name.out" 2>&1; then
        echo "$name: PASS"
    else
        echo "$name: FAIL (see $out/$name.out)"
        fail=1
    fi
}
run_case host_off BASE_PORT=15400 WARRIOR_HOST_CFG=unlock_level=0 WARRIOR_EXPECT=no
run_case host_on BASE_PORT=15420 WARRIOR_CLIENT_CFG=unlock_level=0 WARRIOR_EXPECT=yes
run_case host_stock BASE_PORT=15440 WARRIOR_HOST_PROFILE=stock WARRIOR_CLIENT_CFG=warrior=1 WARRIOR_EXPECT=no
exit "$fail"
