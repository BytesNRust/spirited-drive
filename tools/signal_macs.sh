#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Macs of the Nightly's job signal-macos (nightly.yml's plan): Apple Silicon (macos-15) on every night that runs; Intel (macos-15-intel) once a week, on Sunday's scheduled night (UTC),
# even when the rest of the night does not run (its commit has a green Nightly: the Intel run is the week's only one) but not when another night of that day ran it
# (INTEL_DONE=true, tools/intel_ran_today.sh: a night by hand with `intel` before the late schedule), and by hand with INTEL=true.
# usage: signal_macs.sh      from the environment: EVENT (github.event_name), RUN (the plan's run, true or false), INTEL (the input, by hand), DAY (1-7, Monday 1; default today UTC),
#        INTEL_DONE (true: the Intel Mac ran the signal tests in another night of this day)
# prints macs={"include":[...]} (the job's matrix) and any=true|false (whether the job runs at all), for $GITHUB_OUTPUT
set -eu
day=${DAY:-$(date -u +%u)}
macs=
[ "${RUN:-}" != true ] || macs='{"runner":"macos-15","machine":"macos"}'
if { [ "${EVENT:-}" = schedule ] && [ "$day" = 7 ] && [ "${INTEL_DONE:-}" != true ]; } || [ "${INTEL:-}" = true ]; then
    macs="${macs:+$macs,}{\"runner\":\"macos-15-intel\",\"machine\":\"mac-intel\"}"
fi
echo "macs={\"include\":[$macs]}"
if [ -n "$macs" ]; then echo "any=true"; else echo "any=false"; fi
