#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Gate_base.sh (the pictures' reference and the menus meant to differ) and the merge group's plan, in a scratch repository
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_base.sh REPO
set -u
repo=${1:?usage: gate_nightly_base.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the pictures' reference and the menus meant to differ (gate_base.sh), in a scratch repository: old - mid (a menu meant to differ) - main - batch (another)
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
if command -v git >/dev/null 2>&1; then
    g() { git -C "$work/clone" "$@"; }
    git init -q "$work/clone"
    g commit -q --allow-empty -m old
    old=$(g rev-parse HEAD)
    g commit -q --allow-empty -m mid -m "Expected-Menus: content" -m "Co-Authored-By: t <t@t>"
    g commit -q --allow-empty -m main
    main=$(g rev-parse HEAD)
    g update-ref refs/remotes/origin/main "$main"
    g commit -q --allow-empty -m batch -m "Expected-Menus: game-mode" -m "Co-Authored-By: t <t@t>"
    side=$(g commit-tree -m side "$(g rev-parse "HEAD^{tree}")")
    base() {   # base ENV...: gate_base.sh's lines in $out
        out=$(cd "$work/clone" && env -u EVENT -u FULL -u BASE -u EXPECTED -u GITHUB_REPOSITORY W="$work" GH="$work/gh" "$@" sh "$repo/tools/gate_base.sh" 2>"$work/err")
        rc=$?
    }
    base EVENT=push FULL=false
    [ $rc -eq 0 ] || fail "a push's reference is status $rc: $(cat "$work/err")"
    says "REF_BASE=$main" "REF_EXPECTED=game-mode"
    base EVENT=schedule FULL=true "FAKE_TITLES=$old"
    says "REF_BASE=$old"
    printf '%s\n' "$out" | grep -qxE 'REF_EXPECTED=(game-mode content|content game-mode)' || fail "a night does not expect what the batches since the reference said: $out"
    base EVENT=workflow_dispatch FULL=true "BASE=$main" EXPECTED=options
    says "REF_BASE=$main" "REF_EXPECTED=options"
    base EVENT=workflow_dispatch FULL=false "BASE=$old"
    says "REF_BASE=$old" "REF_EXPECTED="
    base EVENT=schedule FULL=true FAKE_TITLES=
    [ $rc -ne 0 ] || fail "no green Gate on main and no base, yet a reference: $out"
    base EVENT=workflow_dispatch "BASE=$side"
    [ $rc -ne 0 ] || fail "a reference outside the history was taken: $out"
    base EVENT=workflow_dispatch 'BASE=main; echo x'
    [ $rc -ne 0 ] || fail "a base that is no hash was taken: $out"
    # a merge queue group: its base_sha is the reference, and the menus meant to differ are its own commits' since that base
    base EVENT=merge_group FULL=false "BASE=$old"
    [ $rc -eq 0 ] || fail "a merge group's reference is status $rc: $(cat "$work/err")"
    says "REF_BASE=$old"
    printf '%s\n' "$out" | grep -qxE 'REF_EXPECTED=(game-mode content|content game-mode)' || fail "a merge group does not expect what its commits since the base said: $out"
    base EVENT=merge_group FULL=false "BASE=$main"
    says "REF_BASE=$main" "REF_EXPECTED=game-mode"
    # the merge group's plan: never the packages, whatever the group touches (the queue uses no Mac; the nightly full Gate and Build Test build them)
    git clone -q "$work/clone" "$work/mg"
    mg() { git -C "$work/mg" "$@"; }
    mgplan() {   # mgplan BASE ENV...: the plan of a group whose tip is the clone's HEAD
        b=$1; shift
        out=$(cd "$work/mg" && env -u EVENT -u FULL -u MACOS -u LEAKS -u BASE_SHA W="$work" GH="$work/gh" GITHUB_SHA=$(git rev-parse HEAD) EVENT=merge_group BASE_SHA=$b "$@" sh "$repo/tools/gate_plan.sh" 2>"$work/err")
        rc=$?
    }
    mgplan "$main"
    [ $rc -eq 0 ] || fail "a merge group's plan is status $rc: $(cat "$work/err")"
    says run=true full=false macos=false leaks=false packages=false "$arm"   # the macOS Mac comes from the workflow's MACOS, as for a push
    [ "$(nshards release)" -eq 0 ] && [ "$(nshards asan)" -eq 8 ] || fail "a queue group has not the sanitizers in 8 shards and no release build: $out"
    mgplan "$main" MACOS=true
    says macos=true packages=false
    echo x > "$work/mg/CMakeLists.txt"; mg add CMakeLists.txt; mg commit -q -m pack
    mgplan "$main"
    says packages=false   # a group that changes what the packages are made of still builds none
    says slow=false   # a group that touches no network file leaves the slow tests out
    mgplan 0123456789abcdef0123456789abcdef01234567
    says packages=false slow=true   # a base that cannot be fetched builds no packages but runs the slow tests: never skipped on a doubt
    mkdir -p "$work/mg/game/net"; echo x > "$work/mg/game/net/net_protocol.c"; mg add game/net/net_protocol.c; mg commit -q -m net
    mgplan "$main"
    says slow=true   # a group that touches the network runs them
    for f in game/race/input_tick.c game/race/input_tick.h game/viewer/drive_input.c game/viewer/drive_input.h game/race/race_from_menu.c game/main.c third_party/monocypher/monocypher.c; do   # the files the network games go through that carry no net word (the encrypted game's crypto library too)
        mg reset -q --hard HEAD~1
        mkdir -p "$work/mg/$(dirname "$f")"; echo x > "$work/mg/$f"; mg add "$f"; mg commit -q -m files
        mgplan "$main"
        says slow=true   # $f
    done
    mg reset -q --hard HEAD~1
    mkdir -p "$work/mg/tests"; echo x > "$work/mg/tests/net_warrior_host_off.sh"; mg add tests/net_warrior_host_off.sh; mg commit -q -m nettest
    mgplan "$main"
    says slow=true   # and so does one that touches a net_* test
    mg reset -q --hard HEAD~1
    # a group that changes only docs (tools/docs_path.sh) runs nothing: run=false (the gate job passes it); one code file among them, no change at all, or a base that cannot be fetched runs everything
    docbase=$(mg rev-parse HEAD)
    mkdir -p "$work/mg/docs" "$work/mg/notes"; echo x > "$work/mg/docs/a.md"; echo x > "$work/mg/notes/b.txt"; echo x > "$work/mg/README.md"; mg add docs notes README.md; mg commit -q -m docs
    mgplan "$docbase"
    says run=false
    echo x > "$work/mg/game/c_file.c" 2> /dev/null || { mkdir -p "$work/mg/game"; echo x > "$work/mg/game/c_file.c"; }
    mg add game/c_file.c; mg commit -q -m code
    mgplan "$docbase"
    says run=true   # docs and one .c file
    mg reset -q --hard "$docbase"
    mgplan "$docbase"
    says run=true   # no change at all: a doubt
    mg reset -q --hard HEAD
    echo x > "$work/mg/docs/a.md"; mg add docs/a.md; mg commit -q -m docs2
    mgplan 0123456789abcdef0123456789abcdef01234567
    says run=true   # a base that cannot be fetched
    mg reset -q --hard "$docbase"
else
    echo "note: no git: the reference's cases were not run"
fi

gn_done base
