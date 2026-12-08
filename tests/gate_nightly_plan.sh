#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Gate_plan.sh: what a run of gate.yml does (the options, the shards, a night's skip)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_plan.sh REPO
set -u
repo=${1:?usage: gate_nightly_plan.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
plan EVENT=workflow_dispatch FULL=false MACOS=false LEAKS=false
[ $rc -eq 0 ] || fail "a plain run's plan is status $rc: $(cat "$work/err")"
says run=true full=false macos=false leaks=false packages=false slow=true "$arm"   # every event but a queue group runs the slow tests
[ "$(printf '%s\n' "$out" | wc -l)" -eq 8 ] || fail "the plan prints more than its eight lines (they go to GITHUB_OUTPUT): $out"
[ "$(nshards release)" -eq 5 ] && [ "$(nshards asan)" -eq 12 ] || fail "a run by hand has not 5 release and 12 sanitizer shards: $out"
printf '%s\n' "$out" | grep '^matrix=' | grep -q '"shard":5,"shards":5' || fail "the release entries do not say they are shards of 5: $out"
[ ! -f "$work/asked" ] || fail "a run by hand asked whether it may be skipped"
plan EVENT=workflow_dispatch FULL=false MACOS=true LEAKS=true
says run=true full=false macos=true leaks=true packages=false "$arm"
plan EVENT=workflow_dispatch FULL=true MACOS=false LEAKS=false "FAKE_TITLES=${t_gate_full}"
says run=true full=true macos=true leaks=true packages=true slow=true "$both"   # by hand it runs even when the commit is green: that is how a red night is cleared
plan EVENT=schedule FULL=true MACOS= LEAKS= FAKE_TITLES=
says run=true full=true macos=true leaks=true "$both"
plan EVENT=schedule FULL=true "FAKE_TITLES=${t_gate_full}"
says run=false full=true
plan EVENT=schedule FULL=true FAKE_GH_FAILS=1
says run=true   # not known: run it, never skip on a doubt

# the Nightly's Macs for the signal tests (tools/signal_macs.sh, nightly.yml's plan): Apple Silicon on every night that runs; Intel on Sundays (UTC) of the schedule, even when the rest of the night does not run
# (a commit green already) but not when another night of the day ran it (INTEL_DONE=true), and by hand with INTEL=true
macs() {   # macs ENV... EXPECT_INTEL EXPECT_ARM: the job matrix's machines and `any`
    want_arm=$1; want_intel=$2; shift 2
    out=$(env "$@" sh "$repo/tools/signal_macs.sh" 2>&1); rc=$?
    m=$(printf '%s\n' "$out" | sed -n 's/^macs=//p'); a=$(printf '%s\n' "$out" | sed -n 's/^any=//p')
    got_arm=no; got_intel=no
    case $m in *'"runner":"macos-15","machine":"macos"'*) got_arm=yes ;; esac
    case $m in *'"runner":"macos-15-intel","machine":"mac-intel"'*) got_intel=yes ;; esac
    want_any=false; [ "$want_arm$want_intel" = nono ] || want_any=true
    case $m in '{"include":['*']}') ;; *) got_arm=bad ;; esac
    [ $rc -eq 0 ] && [ "$got_arm" = "$want_arm" ] && [ "$got_intel" = "$want_intel" ] && [ "$a" = "$want_any" ] ||
        fail "signal_macs: with $* the Macs are arm=$got_arm intel=$got_intel any=$a, not arm=$want_arm intel=$want_intel (status $rc): $out"
}
macs yes no EVENT=schedule RUN=true DAY=3
macs yes yes EVENT=schedule RUN=true DAY=7
macs no yes EVENT=schedule RUN=false DAY=7
macs no no EVENT=schedule RUN=false DAY=3
macs yes no EVENT=schedule RUN=true DAY=7 INTEL_DONE=true   # a night by hand with intel ran it this day
macs no no EVENT=schedule RUN=false DAY=7 INTEL_DONE=true
macs yes yes EVENT=schedule RUN=true DAY=7 INTEL_DONE=false
macs yes yes EVENT=workflow_dispatch RUN=true DAY=7 INTEL=true INTEL_DONE=true   # by hand it runs always
macs yes no EVENT=workflow_dispatch RUN=true DAY=7
macs yes yes EVENT=workflow_dispatch RUN=true DAY=3 INTEL=true
macs yes no EVENT=workflow_dispatch RUN=true DAY=3 INTEL=false

gn_done plan
