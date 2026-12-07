#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a run of gate.yml does, as lines for GITHUB_OUTPUT: run, full, macos, leaks, runners (the Macs), packages (Build Test too), slow (the tests labelled `slow`, tests/ci/costs-release.txt's 50 s and more, run) and matrix (the Linux test shards, as JSON for the strategy). A full run (the nightly one, or `full` by hand) has every option on.
# A nightly one runs nothing when this commit already has a green full Gate (an unchanged main); a red one, or one that cannot be asked about, runs again.
# A merge queue group (EVENT merge_group) gets no slow tests, except when it touches the network (what the long net_* scripts test: game/net, the link and net_* files of the game, the race's net and
# session files, the input tick and the start of a race that the network games go through, tests/net_*, tests/link_*, tools/link_*, the crypto library third_party/monocypher) or cannot be compared with its base: never skipped on a doubt. Every other event runs them. A merge queue group never gets the packages: the queue uses no Mac (the packages' macOS job is one). They are built in the nightly full Gate and by Build Test (build-test.yml).
# A merge queue group that changes only docs (the list of tools/docs_path.sh) gets run=false, and the gate job passes it with no test: fail closed, any doubt runs everything.
# usage: gate_plan.sh      from the environment: EVENT (github.event_name), FULL, MACOS, LEAKS (true or anything else), BASE_SHA (the group's base), GITHUB_SHA; GH as gate_full_green.sh
set -u
. "$(dirname "$0")/docs_path.sh"
full=false macos=false leaks=false run=true packages=false slow=true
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
    slow=false
    if git fetch -q --depth=1 origin "${BASE_SHA:-}" 2> /dev/null &&
        changed=$(git diff --name-only "${BASE_SHA:-}" "${GITHUB_SHA:-HEAD}" -- game/net 'game/frontend/net_*' 'game/frontend/link_*' game/frontend/central_glue_net_setup.c game/frontend/menu_glue_network.c \
            'game/race/race_net*' 'game/race/race_session.*' 'game/race/session_rules.*' 'tests/net_*' 'tests/link_*' 'tools/link_*' tools/free_udp_ports.py third_party/monocypher \
            game/race/input_tick.c game/race/input_tick.h game/viewer/drive_input.c game/viewer/drive_input.h game/race/race_from_menu.c game/main.c); then
        [ -z "$changed" ] || slow=true
    else
        slow=true
        echo "gate_plan: the group cannot be compared with its base: the slow tests run" >&2
    fi
    # a group that changes only docs (tools/docs_path.sh's list) runs nothing: the gate job takes that as a pass. Any doubt (no base, no list, an empty list) runs everything. --no-renames: a file moved out of docs/ counts by both names
    if files=$(git diff --no-renames --name-only "${BASE_SHA:-}" "${GITHUB_SHA:-HEAD}" 2> /dev/null) && [ -n "$files" ]; then
        if printf '%s\n' "$files" | while IFS= read -r f; do docs_path "$f" || exit 1; done; then
            run=false
            echo "gate_plan: the group changes only docs: nothing to run" >&2
        fi
    fi
fi
# the Linux test shards, one entry each: {build, shard, shards}
shards_of() {   # shards_of BUILD COUNT: the entries of one build
    n=1
    while [ "$n" -le "$2" ]; do
        printf '{"build":"%s","shard":%s,"shards":%s}' "$1" "$n" "$2"
        [ "$n" -lt "$2" ] && printf ','
        n=$((n + 1))
    done
}
if [ "${EVENT:-}" = merge_group ]; then
    matrix="{\"include\":[$(shards_of asan 8)]}"
else
    matrix="{\"include\":[$(shards_of release 5),$(shards_of asan 12)]}"
fi
printf '%s\n' "run=$run" "full=$full" "macos=$macos" "leaks=$leaks" "runners=$runners" "packages=$packages" "slow=$slow" "matrix=$matrix"
