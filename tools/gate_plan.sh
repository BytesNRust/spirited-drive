#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a run of gate.yml does, as lines for GITHUB_OUTPUT: run, full, macos, leaks, runners (the Macs) and packages (Build Test too). A full run (the nightly one, or `full` by hand) has every option on.
# A nightly one runs nothing when this commit already has a green full Gate (an unchanged main); a red one, or one that cannot be asked about, runs again.
# A merge queue group (EVENT merge_group) gets the packages when it touches what they are made of (the same list as tools/gate_candidate.sh's, which goes after its week); a group that cannot be compared gets them: never skipped on a doubt.
# usage: gate_plan.sh      from the environment: EVENT (github.event_name), FULL, MACOS, LEAKS (true or anything else), BASE_SHA (the group's base), GITHUB_SHA; GH as gate_full_green.sh
set -u
full=false macos=false leaks=false run=true packages=false
runners='["macos-15"]'
[ "${MACOS:-}" != true ] || macos=true
[ "${LEAKS:-}" != true ] || leaks=true
if [ "${FULL:-}" = true ]; then
    full=true macos=true leaks=true packages=true
    runners='["macos-15","macos-15-intel"]'
    if [ "${EVENT:-}" = schedule ] && sh "$(dirname "$0")/gate_full_green.sh" "${GITHUB_SHA:-}"; then
        run=false
        echo "gate_plan: this commit has a green full Gate already: nothing to do" >&2
    fi
elif [ "${EVENT:-}" = merge_group ]; then
    if git fetch -q --depth=1 origin "${BASE_SHA:-}" 2>/dev/null &&
        changed=$(git diff --name-only "${BASE_SHA:-}" "${GITHUB_SHA:-HEAD}" -- CMakeLists.txt '*/CMakeLists.txt' cmake packaging 'tools/package_*' 'tools/*_smoke.sh' tools/check_dmg_contents.sh \
            tools/release_checksums.sh tools/spirited_icon.py tools/studio_icon.py data LICENSE NOTICE.md LICENSES game/sys/spirited.rc.in 'game/tnfs_version.*' \
            .github/workflows/build-test.yml .github/workflows/release.yml); then
        [ -z "$changed" ] || packages=true
    else
        packages=true
        echo "gate_plan: the group cannot be compared with its base: the packages are built" >&2
    fi
fi
printf '%s\n' "run=$run" "full=$full" "macos=$macos" "leaks=$leaks" "runners=$runners" "packages=$packages"
