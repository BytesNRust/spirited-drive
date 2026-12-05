#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The nightly full Gate: tools/gate_full_green.sh (has this commit a green full Gate on main?), tools/gate_plan.sh (what a run of gate.yml does) and tools/gate_base.sh (the
# pictures' reference and the menus meant to differ) with a made-up GitHub (gh) and a scratch git repository, and the workflows that use them: gate.yml (schedule, title, options), release.yml (no release without the commit's green runs: tools/gate_release_green.sh), build-test.yml (the packages, with no data). No network.
# usage: gate_nightly.sh REPO
set -u
repo=${1:?usage: gate_nightly.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) &&
    wf_checks=$(name checks_workflow) &&
    wf_release=$(name release_workflow) &&
    wf_validate=$(name validate_workflow) &&
    wf_nightly=$(name nightly_workflow) &&
    wf_nchecks=$(name nightly_checks_workflow) &&
    wf_macos_main=$(name macos_main_workflow) &&
    wf_queue=$(name queue_workflow) &&
    wf_build_test=$(name build_test_workflow) &&
    t_gate_full=$(name gate_full_title) &&
    t_validate_slow=$(name validate_slow_title) &&
    l_nightly=$(name nightly_label) || { echo "gate_nightly: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
export wf_gate wf_checks wf_release wf_validate wf_nightly wf_nchecks wf_macos_main wf_queue wf_build_test   # the made-up gh's below read them
for f in "$wf_gate" "$wf_checks" "$wf_release" "$wf_validate" "$wf_nightly" "$wf_nchecks" "$wf_macos_main" "$wf_queue" "$wf_build_test"; do
    [ -f "$repo/.github/workflows/$f" ] || fail "tests/ci/workflows.txt names $f, which is not in .github/workflows"
done
sha=1111111111111111111111111111111111111111
# tools/ci_name.sh: the value is the rest of the line (a title has spaces), a key that is not there is status 1 and nothing said on the output, another table by CI_NAMES
printf '# a comment\nwhole_title Gate · full\n  \nsome_file some-file.yml\n' > "$work/names.txt"
[ "$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" whole_title)" = "Gate · full" ] || fail "ci_name.sh does not give a title with spaces whole"
[ "$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" some_file)" = some-file.yml ] || fail "ci_name.sh does not give a file's name"
out=$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" no_such_key 2> /dev/null); rc=$?
[ $rc -eq 1 ] && [ -z "$out" ] || fail "a key that is not in the table is status 1 with nothing on the output (status $rc): $out"
out=$(CI_NAMES="$work/none.txt" sh "$repo/tools/ci_name.sh" some_file 2> /dev/null); rc=$?
[ $rc -eq 2 ] || fail "no table is status 2 (status $rc)"

# the made-up gh: notes what it was asked; prints the titles of the green runs it was given
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case "$*" in
*"-w ${wf_nightly}"*) echo "${FAKE_NIGHTLY-0}" ;;   # the Nightly's green runs on a commit: a count
*) [ -z "${FAKE_TITLES:-}" ] || printf '%s\n' "$FAKE_TITLES" ;;
esac
SH
chmod +x "$work/gh"
# a rename in the table reaches the scripts: gate_full_green.sh asks the renamed workflow, and a table without a name is not a guess
printf 'gate_workflow renamed-gate.yml\ngate_full_title Renamed full\nnightly_workflow nightly.yml\n' > "$work/renamed.txt"
: > "$work/asked"
out=$(W="$work" GH="$work/gh" FAKE_TITLES="Renamed full" CI_NAMES="$work/renamed.txt" sh "$repo/tools/gate_full_green.sh" "$sha" 2>&1); rc=$?
[ $rc -eq 0 ] || fail "gate_full_green.sh does not take the renamed full Gate title (status $rc): $out"
grep -qF -e "-w renamed-gate.yml" "$work/asked" || fail "gate_full_green.sh did not ask for the renamed workflow: $(cat "$work/asked")"
out=$(W="$work" GH="$work/gh" CI_NAMES="$work/none.txt" sh "$repo/tools/gate_full_green.sh" "$sha" 2>&1); rc=$?
[ $rc -eq 2 ] || fail "gate_full_green.sh with no names is status 2, not a guess (status $rc): $out"

green() {   # green SHA ENV...: gate_full_green.sh; its status in $rc, its output in $out
    s=$1; shift
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh" "$@" sh "$repo/tools/gate_full_green.sh" "$s" 2>&1)
    rc=$?
}
green $sha "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "a green full run is status $rc: $out"
for word in "run list" "${wf_gate}" "--branch main" "--commit $sha" "--status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
green $sha FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "a green Nightly is status $rc: $out"
green $sha FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "a green run that was not full counts (status $rc): $out"
green $sha FAKE_TITLES=
[ $rc -eq 1 ] || fail "no run at all is status $rc: $out"
green $sha FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
green abc123 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 2 ] && [ ! -f "$work/asked" ] || fail "a short hash was asked about (status $rc): $out"

# validate.yml's plan (tools/validate_plan.sh): a no-op when the commit has a green Validate or a green full Gate; a doubt runs it
cat > "$work/gh_validate" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case $* in
*"-w ${wf_nightly}"*) echo "${FAKE_NIGHTLY-0}" ;;
*"${wf_validate}"*) [ -z "${FAKE_VAL:-}" ] || printf '%s\n' "$FAKE_VAL" ;;
*) [ -z "${FAKE_TITLES:-}" ] || printf '%s\n' "$FAKE_TITLES" ;;
esac
SH
chmod +x "$work/gh_validate"
vplan() {   # vplan ENV...: validate_plan.sh's line in $out
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh_validate" GITHUB_SHA=$sha "$@" sh "$repo/tools/validate_plan.sh" 2>"$work/err")
    rc=$?
}
vplan FAKE_VAL=Validate
[ $rc -eq 0 ] && [ "$out" = run=false ] || fail "a commit with a green Validate runs again (status $rc): $out"
grep -qF -e "${wf_validate}" "$work/asked" && grep -qF -e "--commit $sha" "$work/asked" || fail "validate_plan.sh did not ask for this commit's Validate runs: $(cat "$work/asked")"
vplan FAKE_VAL="${t_validate_slow}"
[ "$out" = run=false ] || fail "a green slow Validate does not cover a run without slow: $out"
vplan FAKE_VAL=Validate SLOW=true
[ "$out" = run=true ] || fail "a green Validate without slow covers a run with slow: $out"
vplan FAKE_VAL="${t_validate_slow}" SLOW=true
[ "$out" = run=false ] || fail "a green slow Validate does not cover a run with slow: $out"
vplan FAKE_VAL=Validate SLOW=true "FAKE_TITLES=${t_gate_full}"
[ "$out" = run=false ] || fail "a green full Gate does not cover a run with slow: $out"
vplan "FAKE_TITLES=${t_gate_full}"
[ "$out" = run=false ] || fail "a commit with a green full Gate runs Validate: $out"
vplan FAKE_TITLES=Gate
[ "$out" = run=true ] || fail "a Gate that was not full skips Validate: $out"
vplan FAKE_TITLES=
[ "$out" = run=true ] || fail "a commit with nothing green does not run Validate: $out"
vplan FAKE_GH_FAILS=1
[ "$out" = run=true ] || fail "a gh that fails skips Validate: $out"
vplan FAKE_GH_FAILS=1 SLOW=true
[ "$out" = run=true ] || fail "a gh that fails skips Validate with slow: $out"
vplan GITHUB_SHA=abc123
[ $rc -eq 1 ] || fail "a short hash was taken (status $rc): $out"

plan() {   # plan ENV...: gate_plan.sh's lines in $out
    rm -f "$work/asked"
    out=$(env -u EVENT -u FULL -u MACOS -u LEAKS W="$work" GH="$work/gh" GITHUB_SHA=$sha "$@" sh "$repo/tools/gate_plan.sh" 2>"$work/err")
    rc=$?
}
says() {   # says LINE...: the plan has exactly these among its lines
    for line in "$@"; do printf '%s\n' "$out" | grep -qxF -e "$line" || fail "the plan has no '$line': $out"; done
}
arm='runners=["macos-15"]'
both='runners=["macos-15","macos-15-intel"]'
plan EVENT=workflow_dispatch FULL=false MACOS=false LEAKS=false
[ $rc -eq 0 ] || fail "a plain run's plan is status $rc: $(cat "$work/err")"
says run=true full=false macos=false leaks=false packages=false slow=true "$arm"   # every event but a queue group runs the slow tests
[ "$(printf '%s\n' "$out" | wc -l)" -eq 8 ] || fail "the plan prints more than its eight lines (they go to GITHUB_OUTPUT): $out"
# the Linux shards: the release build in 5 and the sanitizers in 12 (a night, a candidate, a run by hand), as the strategy's JSON
nshards() {   # nshards BUILD: how many entries of that build the plan's matrix has
    printf '%s\n' "$out" | grep '^matrix=' | grep -o "\"build\":\"$1\"" | wc -l | tr -d ' '
}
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

# what a release asks of the tagged commit (gate_release_green.sh): a green Gate (the queue's, a candidate's, or a full one on main), a green Checks run (the queue's or by hand) and macOS green (macos-main.yml's run, or the Macs of a candidate's or a full Gate)
cat > "$work/gh_rel" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case "$*" in
*"-w ${wf_nightly}"*"--commit"*) echo "${FAKE_NIGHTLY-0}" ;;
*"-w ${wf_validate}"*) echo "${FAKE_MAC-0}" ;;
*"-w ${wf_checks}"*) echo "${FAKE_CHECKS:-0}" ;;
*"-w ${wf_queue} -e merge_group"*) echo "${FAKE_QUEUE-0}" ;;
*"--branch gate-candidate"*) echo "${FAKE_CANDIDATE-0}" ;;
*"--commit"*) [ -z "${FAKE_TITLES:-}" ] || echo "$FAKE_TITLES" ;;
*) [ -z "${FAKE_NIGHT:-}" ] || echo "$FAKE_NIGHT" ;;
esac
SH
chmod +x "$work/gh_rel"
release() {   # release ENV...: gate_release_green.sh on $sha; its status in $rc, its output in $out
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh_rel" "$@" sh "$repo/tools/gate_release_green.sh" $sha 2>&1)
    rc=$?
}
release FAKE_CANDIDATE=1 FAKE_CHECKS=1
[ $rc -eq 0 ] || fail "a green candidate Gate and Checks are status $rc: $out"
for word in "-w ${wf_gate} --branch gate-candidate -e push --commit $sha --status success" "-w ${wf_checks} -e workflow_dispatch --commit $sha --status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning with no red night: $out"
release FAKE_CHECKS=1 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "a green full Gate on the commit does not count (status $rc): $out"
release FAKE_CHECKS=1 FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "released with no green Gate (status $rc): $out"
release FAKE_CANDIDATE=1
[ $rc -eq 1 ] || fail "released with no green Checks (status $rc): $out"
release FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=failure 123 abcdef"
[ $rc -eq 0 ] || fail "a red night blocks the release (status $rc): $out"
printf '%s\n' "$out" | grep -q '::warning::.*Nightly.*failure.*123' || fail "a red night is not said: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=success 124 abcdef"
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning for a green night: $out"
release FAKE_CHECKS=1 FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "a green Nightly on the commit does not count as a green night (status $rc): $out"
grep -qF -e "-w ${wf_nightly} --branch main --commit $sha --status success" "$work/asked" || fail "gh was not asked for the Nightly's runs: $(cat "$work/asked")"
release FAKE_CANDIDATE= FAKE_CHECKS=1
[ $rc -eq 2 ] || fail "an answer that is no count passed for a green Gate (status $rc): $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for green Checks (status $rc): $out"
# the queue's run (queue.yml, which calls the Gate) is Linux only: its release tests come from a PR run by hand (or the night), and macOS green from a Validate run (or the Macs of a full Gate)
release FAKE_QUEUE=1 FAKE_CHECKS=1 FAKE_MAC=1
[ $rc -eq 0 ] || fail "the queue's Gate and Checks and a green Validate are status $rc: $out"
for word in "-w ${wf_queue} -e merge_group --commit $sha --status success" "-w ${wf_checks} -e workflow_dispatch --commit $sha --status success" "-w ${wf_validate} --commit $sha --status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
release FAKE_QUEUE=1 FAKE_CHECKS=1
[ $rc -eq 1 ] || fail "released with no macOS run on the commit (status $rc): $out"
printf '%s\n' "$out" | grep -q 'no green macOS' || fail "a missing macOS run is not said: $out"
printf '%s\n' "$out" | grep -qF 'gh workflow run '"${wf_validate}"' --ref vX.Y.Z' || fail "the refusal does not give the command that runs Validate on the tag: $out"
grep -q 'workflow run' "$work/asked" && fail "the check dispatched a workflow itself (a backtick in its message ran as a command): $(cat "$work/asked")"
release FAKE_QUEUE=1 FAKE_CHECKS=1 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "the Macs of a full Gate do not count for macOS (status $rc): $out"
release FAKE_QUEUE=1 FAKE_MAC=1 FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "the Nightly on the commit gives the release tests and the Macs, with the queue's run (status $rc): $out"
release FAKE_QUEUE=1 FAKE_MAC=1
[ $rc -eq 1 ] || fail "released with no Checks run (status $rc): $out"
release FAKE_CHECKS=1 FAKE_MAC=1
[ $rc -eq 1 ] || fail "released with no Gate (status $rc): $out"
release FAKE_QUEUE=1 FAKE_CHECKS=1 FAKE_MAC=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for macOS (status $rc): $out"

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
    for f in game/race/input_tick.c game/race/input_tick.h game/viewer/drive_input.c game/viewer/drive_input.h game/race/race_from_menu.c game/main.c; do   # the files the network games go through that carry no net word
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

# the check that holds a pull request that carries needs-owner (owner_ok.sh), with a made-up gh that answers the labels
cat > "$work/gh_labels" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked_labels"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
printf '%s\n' $FAKE_LABELS
SH
chmod +x "$work/gh_labels"
owner() {   # owner ENV...: owner_ok.sh's status in $rc, its words in $out
    rm -f "$work/asked_labels"
    out=$(env -u EVENT -u PR -u LABEL W="$work" GH="$work/gh_labels" GITHUB_REPOSITORY=o/r "$@" sh "$repo/tools/owner_ok.sh" 2>&1)
    rc=$?
}
owner EVENT=pull_request_target PR=7 FAKE_LABELS="bug docs"
[ $rc -eq 0 ] || fail "a pull request with no needs-owner is held (status $rc): $out"
grep -qF 'repos/o/r/issues/7/labels' "$work/asked_labels" || fail "owner_ok did not read the pull request's labels from GitHub: $(cat "$work/asked_labels")"
owner EVENT=pull_request_target PR=7 "FAKE_LABELS=bug needs-owner"
[ $rc -eq 1 ] || fail "a pull request with needs-owner passed (status $rc): $out"
owner EVENT=pull_request_target PR=7 "FAKE_LABELS=not-needs-owner needs-owner-later"
[ $rc -eq 0 ] || fail "a label that only contains the word holds the pull request (status $rc): $out"
owner EVENT=pull_request_target PR=7 FAKE_GH_FAILS=1
[ $rc -eq 1 ] || fail "labels that cannot be read passed (status $rc): $out"
owner EVENT=pull_request_target PR= FAKE_LABELS=
[ $rc -eq 1 ] || fail "no pull request number passed (status $rc): $out"
owner EVENT=pull_request_target 'PR=7/../x' FAKE_LABELS=
[ $rc -eq 1 ] && [ ! -f "$work/asked_labels" ] || fail "a number that is no number was asked about (status $rc): $out"
owner EVENT=merge_group PR= "FAKE_LABELS=needs-owner"
[ $rc -eq 0 ] && [ ! -f "$work/asked_labels" ] || fail "the queue's run is not just a report (status $rc): $out"
owner EVENT=pull_request_target PR=7 LABEL=held "FAKE_LABELS=held"
[ $rc -eq 1 ] || fail "the label name is not LABEL (status $rc): $out"

# Checks on a pull request: docs-only (checks_docs_only.sh) skips the three required jobs; anything else, and any doubt, runs them
cat > "$work/gh_files" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked_files"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
[ -z "${FAKE_FILES:-}" ] || printf '%s\n' "$FAKE_FILES"
SH
chmod +x "$work/gh_files"
docs() {   # docs ENV...: checks_docs_only.sh's line in $out
    rm -f "$work/asked_files"
    out=$(env -u EVENT -u PR W="$work" GH="$work/gh_files" GITHUB_REPOSITORY=o/r "$@" sh "$repo/tools/checks_docs_only.sh" 2>&1)
    rc=$?
}
docs EVENT=pull_request PR=9 "FAKE_FILES=README.md
docs/a/b.md
notes/x.txt
docs/img.png"
[ "$out" = docs_only=true ] || fail "a docs-only pull request is not docs_only: $out"
grep -qF 'repos/o/r/pulls/9/files' "$work/asked_files" || fail "the pull request's files were not asked from GitHub"
docs EVENT=pull_request PR=9 "FAKE_FILES=docs/a.md
game/main.c"
[ "$out" = docs_only=false ] || fail "a pull request with code is docs_only: $out"
docs EVENT=pull_request PR=9 "FAKE_FILES=mymd
docs.md.c
notesx/a.md.c"
[ "$out" = docs_only=false ] || fail "a name that only looks like docs is docs_only: $out"
docs EVENT=pull_request PR=9 "FAKE_FILES=a/b/README.md"
[ "$out" = docs_only=true ] || fail "a .md file in a folder is not docs_only: $out"
docs EVENT=pull_request PR=9 FAKE_FILES=
[ "$out" = docs_only=false ] || fail "an empty file list is docs_only: $out"
docs EVENT=pull_request PR=9 FAKE_GH_FAILS=1
[ "$out" = docs_only=false ] || fail "a file list that cannot be read is docs_only: $out"
docs EVENT=merge_group PR= "FAKE_FILES=docs/a.md"
[ "$out" = docs_only=false ] && [ ! -f "$work/asked_files" ] || fail "the queue's group skips the Checks: $out"
docs EVENT=pull_request 'PR=9/../x' "FAKE_FILES=docs/a.md"
[ "$out" = docs_only=false ] || fail "a number that is no number was asked about: $out"

# the workflows
gate=$repo/.github/workflows/${wf_gate}
rel=$repo/.github/workflows/${wf_release}
bt=$repo/.github/workflows/${wf_build_test}
has() { grep -qF -e "$2" "$1" || fail "$(basename "$1") has no '$2'"; }
# gate.yml is called by queue.yml (the queue) and nightly.yml; it has no trigger of a pull request or of the queue itself (a pull request has pr.yml, whose `result` main requires)
grep -vE '^ *#' "$gate" | grep -qE '^  (merge_group|pull_request):' && fail "${wf_gate} starts on a pull request or a merge group itself: queue.yml and pr.yml are the triggers"
has "$gate" "  workflow_call:"
# a copy of the file that runs a job on a pull request (it has none now) still fails the job gate
# a failed plan is a red gate on the queue's group: after the pull request's early exit, the job gate wants the plan's success, and every job's result
awk '/if \[ "\$\{\{ github.event_name \}\}" = pull_request \]; then/ { pr = 1 } pr && /^          fi$/ { fi = 1; next } fi && /test "\$\{\{ needs.plan.result \}\}" = success/ { ok = 1 } END { exit !ok }' "$gate" || fail "${wf_gate}'s job gate does not want the plan's success after the pull request exit"
has "$gate" "    if: github.event_name != 'pull_request'"
has "$gate" 'if [ "${{ github.event_name }}" = pull_request ]; then'
has "$gate" 'test "$r" = skipped || { echo "a pull request ran a Gate job ($r)"; exit 1; }'
grep -vE '^ *#' "$gate" | grep -q 'pull_request_target' && fail "${wf_gate} is on pull_request_target: it holds the CD data"
for job in test test-macos pictures pictures-intel packages; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: .*plan/ { found = 1 } END { exit !found }' "$gate" ||
        fail "${wf_gate}'s job $job does not need plan: on a pull request it would not be skipped"
done
has "$gate" "MACOS: \${{ github.event_name == 'push' || inputs.macos }}"
has "$gate" "BASE_SHA: \${{ github.event.merge_group.base_sha }}"
has "$gate" "needs.plan.outputs.packages == 'true'"
chk=$repo/.github/workflows/${wf_checks}
# the link game's Warrior cases run in Nightly Checks only, never in the Gate: one job there holds the CD's data, runs the script and prints no test's output
nightly=$repo/.github/workflows/${wf_nchecks}
has "$nightly" "  warrior-link:"
has "$nightly" "    environment: cd-data"
has "$nightly" "    if: github.ref == 'refs/heads/main'"
has "$nightly" 'run: nix develop -c bash tools/link_loopback_warrior.sh build'
[ "$(grep -c 'environment: cd-data' "$nightly")" -eq 1 ] || fail "${wf_nchecks} has another job with the CD's data than warrior-link"
[ "$(grep -c 'uses: ./.github/actions/cd-data' "$nightly")" -eq 1 ] || fail "${wf_nchecks} fetches the CD's data in more than one job"
wl=$(awk '/^  warrior-link:/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { on = 0 } on' "$nightly" | grep -vE '^ *#')
printf '%s\n' "$wl" | grep -qE 'upload-artifact|--output-on-failure|cache/save|ctest| -VV? ' && fail "warrior-link prints a test's output, or saves something made from the data"
printf '%s\n' "$wl" | grep -A1 'Delete the CD data' | grep -q 'if: always()' || fail "warrior-link does not delete the CD's data when it fails"
printf '%s\n' "$wl" | awk '/uses: .\/.github\/actions\/cd-data/ { f = NR } /uses: actions\/checkout/ { c = NR } /cachix|actions\/cache/ { if (!x) x = NR } END { exit !(c && f && f > c && (!x || f < x)) }' || fail "warrior-link's data step is not right after the checkout and before any other action"
grep -q 'link_loopback_warrior' "$gate" && fail "${wf_gate} runs the Warrior's link cases: they are for ${l_nightly} only"
[ ! -f "$repo/tools/link_loopback_warrior.sh" ] || grep -q 'warrior' "$repo/tools/link_loopback.sh" || fail "tools/link_loopback_warrior.sh calls a mode link_loopback.sh does not have"
# the queue's group branches (gh-readonly-queue/...) get their merge_group run only: a workflow that runs on every branch push must leave them out, or its push run (same ref, same concurrency group)
# cancelled the queue's Checks and failed PR 18's first try; and no concurrency group lets anything cancel a queue run
for f in "$repo"/.github/workflows/*.yml; do
    if grep -vE '^ *#' "$f" | grep -qE "branches: \['\*\*'"; then
        grep -vE '^ *#' "$f" | grep -qF "'!gh-readonly-queue/**'" || fail "$(basename "$f") runs on every branch push but not without gh-readonly-queue/**"
    fi
done
# a queue group's run is keyed on its commit, not its ref: the queue reuses a group's branch name when a PR is queued again, and an older group's run still going held the new group's run pending
has "$chk" "  group: pr-\${{ github.ref }}"
has "$gate" "  group: gate-\${{ github.event_name == 'merge_group' && format('queue-{0}', github.sha) || github.ref }}"
# every workflow that runs on merge_group and has a concurrency group names the commit in it for that event, never the ref alone
for f in "$repo"/.github/workflows/*.yml; do
    grep -vE '^ *#' "$f" | grep -q '^  merge_group:' || continue
    g=$(grep -vE '^ *#' "$f" | grep -E '^  group:' || true)
    case $g in '') ;; *github.sha*) ;; *) fail "$(basename "$f")'s concurrency group keys a merge_group run on the ref: $g" ;; esac
done
# Gate: any run other than a queue group's stays one at a time per ref (the schedule's, gate-candidate's)
grep -vE '^ *#' "$gate" | grep -E '^  group:' | grep -qF '|| github.ref }}' || fail "${wf_gate}'s concurrency group no longer serialises the other runs by ref"
has "$chk" "  cancel-in-progress: \${{ github.ref != 'refs/heads/main' }}"
for f in "$repo"/.github/workflows/*.yml; do
    # a workflow that cancels in progress and runs on merge_group must not cancel that event's run
    grep -vE '^ *#' "$f" | grep -q '^  merge_group:' || continue
    line=$(grep -vE '^ *#' "$f" | grep -E '^  cancel-in-progress:' || true)
    case $line in '' | *merge_group*) ;; *) fail "$(basename "$f") can cancel a merge_group run: $line" ;; esac
done
has "$chk" "run: sh tools/checks_docs_only.sh >> \"\${GITHUB_OUTPUT:?}\""
grep -A1 '^  pull_request:' "$chk" | grep -q paths-ignore && fail "${wf_checks} has a paths-ignore on pull_request: a docs-only PR would not report its required jobs"
# the three required jobs report on every pull request: each waits for "changes" and skips on docs only
for job in linux macos windows; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: changes$/ { n = 1 } on && /^    if: .*!cancelled\(\) .*!\(needs\.changes\.result == .success. && needs\.changes\.outputs\.docs_only == .true.\)/ { i = 1 } END { exit !(n && i) }' "$chk" ||
        fail "${wf_checks}'s job $job does not skip on a docs-only change, or does not fail closed (!cancelled() and a changes that succeeded)"
done
# mac · build: a pull request's Mac, build and warnings only (no tests, not required), skipped on docs-only; it must not run in the queue or on main
awk '$0 == "  mac-build:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: mac · build$/ { a = 1 } on && /^    needs: changes$/ { b = 1 } on && /^    if: .*github\.event_name == .pull_request. .*docs_only/ { c = 1 } on && /ctest/ { d = 1 } END { exit !(a && b && c && !d) }' "$chk" ||
    fail "${wf_checks}'s job mac-build is not named 'mac · build', does not wait for changes, does not run on pull_request only and skip docs-only, or runs tests"
# owner ok is a job of pr.yml (on a pull request only; a label change runs the workflow again) and of queue.yml (it only reports there), both through tools/owner_ok.sh; no workflow of its own
[ ! -e "$repo/.github/workflows/owner-ok.yml" ] || fail "owner-ok.yml is still there: owner ok is a job of pr.yml and queue.yml"
has "$chk" "    types: [opened, reopened, synchronize, labeled, unlabeled]"
has "$chk" "  owner-ok:"
has "$chk" "    name: owner ok"
has "$chk" "    if: github.event_name == 'pull_request'"
has "$chk" 'run: sh tools/owner_ok.sh'
grep -vE '^ *#' "$chk" | grep -q 'pull_request_target' && fail "${wf_checks} is on pull_request_target"   # it started no job on main (startup_failure, 2026-12-03)
# the required check: `result` in pr.yml and in queue.yml (one name for both moments), and no other job of them is named like the old required ones
qu=$repo/.github/workflows/${wf_queue}
for f in "$chk" "$qu"; do
    awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: result$/ { n = 1 } on && /^    if: always\(\)$/ { a = 1 } END { exit !(n && a) }' "$f" ||
        fail "$(basename "$f") has no job result named 'result' that runs always()"
done
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs: \[changes, linux, windows, docs, owner-ok\]/ { f = 1 } on && /run: sh tools\/pr_result.sh/ { r = 1 } END { exit !(f && r) }' "$chk" || fail "${wf_checks}'s result does not need changes, linux, windows, docs and owner-ok and run tools/pr_result.sh"
# pr.yml's job docs: a docs-only pull request runs the tests that read docs (no build, no CD data); skipped on anything else, and only when changes succeeded
awk '$0 == "  docs:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: docs · tests$/ { a = 1 } on && /^    needs: changes$/ { b = 1 } on && /^    if: .*needs\.changes\.result == .success. && needs\.changes\.outputs\.docs_only == .true./ { c = 1 } on && /ctest --test-dir build -L docs/ { d = 1 } on && /--build|cmake --build|cd-data|secrets/ { e = 1 } END { exit !(a && b && c && d && !e) }' "$chk" ||
    fail "${wf_checks}'s job docs is not 'docs · tests', does not wait for changes, does not run only on a succeeded docs-only changes, does not run ctest -L docs, or builds or takes the CD data"
# result runs tools/pr_result.sh from the repository: it must check out first (a job without a checkout cannot open the script, and result would be red on every pull request)
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /uses: actions\/checkout@[0-9a-f]{40}/ { co = NR } on && /run: sh tools\/pr_result.sh/ { run = NR } END { exit !(co && run && co < run) }' "$chk" ||
    fail "${wf_checks}'s result does not check out (a pinned actions/checkout) before it runs tools/pr_result.sh"
has "$qu" "  merge_group:"
has "$qu" "    uses: ./.github/workflows/${wf_gate}"
has "$qu" "  owner-ok:"
has "$qu" 'run: sh tools/owner_ok.sh'
has "$qu" "    needs: [owner-ok, linux]"
grep -vE '^ *#' "$qu" | grep -qE '^  (push|pull_request|pull_request_target|schedule|workflow_dispatch):' && fail "${wf_queue} has a trigger other than the merge queue"
# the CD data's secrets exist only in the environment cd-data: a called job gets one only when its caller passes it by name (unpassed it is an empty string, with no error). The callees declare both as required (a missing one fails loudly), every caller that
# runs on main or the queue passes both by name and nothing more (never `inherit`), and no pull request's workflow passes them (a pull request's code must never be handed the key)
for callee in "$gate" "$repo/.github/workflows/${wf_validate}" "$repo/.github/workflows/${wf_nchecks}"; do
    awk '/^  workflow_call:/ { on = 1; next } /^  [a-z_]+:/ { on = 0 } on && /^    secrets:/ { s = 1 } on && /^      CD_AGE_KEY:/ { k = 1; want = 1; next } on && /^      CD_REPO_TOKEN:/ { t = 1; want = 1; next } want && /required: true/ { r++; want = 0 } END { exit !(s && k && t && r == 2) }' "$callee" ||
        fail "$(basename "$callee") does not declare CD_AGE_KEY and CD_REPO_TOKEN as required secrets of its workflow_call"
done
passes() {   # passes FILE JOB: JOB's call passes CD_AGE_KEY and CD_REPO_TOKEN by name, and only them
    awk -v job="  $2:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    secrets:/ { s = 1; ins = 1; next } on && ins && /^      CD_AGE_KEY: \$\{\{ secrets\.CD_AGE_KEY \}\}/ { k = 1; next } on && ins && /^      CD_REPO_TOKEN: \$\{\{ secrets\.CD_REPO_TOKEN \}\}/ { t = 1; next } on && ins && /^      [A-Za-z_]+:/ { bad = 1 } on && ins && /^    [a-z]/ { ins = 0 } END { exit !(s && k && t && !bad) }' "$1"
}
passes "$qu" linux || fail "${wf_queue}'s call of gate.yml does not pass CD_AGE_KEY and CD_REPO_TOKEN by name (and only them)"
grep -vE '^ *#' "$qu" | grep -q 'secrets: inherit' && fail "${wf_queue} hands every secret to the call"
awk '/^  linux:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      macos: false/ { f = 1 } END { exit !f }' "$qu" || fail "${wf_queue} does not pass macos: false (the input's default is on: the queue's group would run the Macs)"
grep -vE '^ *#' "$chk" | grep -qE 'secrets\.CD_|secrets:|CD_AGE_KEY|CD_REPO_TOKEN|cd-data' && fail "${wf_checks} (a pull request's workflow) names the CD data's secrets or environment"
grep -vE '^ *#' "$qu" | grep -qE '^  group:' && fail "${wf_queue} has a concurrency group of its own: gate.yml's keys the group on the queue's commit"
awk '/^  linux:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: write/ { f = 1 } END { exit !f }' "$qu" || fail "${wf_queue}'s call of gate.yml does not grant actions: write (its cancel step)"
[ "$(grep -vE '^ *#' "$qu" | grep -c 'issues: write')" -eq 0 ] || fail "${wf_queue} grants issues: write"
# main's ruleset asks for a check named "result": any workflow's job of that name would satisfy it, so only pr.yml and queue.yml have one (a job's check is its `name:`, or its key when it has none)
for f in "$repo"/.github/workflows/*.yml; do
    n=$(grep -vE '^ *#' "$f" | awk '/^    name:/ { v = $0; sub(/^    name:[[:space:]]*/, "", v); gsub(/["'"'"']/, "", v); sub(/[[:space:]]+$/, "", v); if (v == "result") c++ } END { print c + 0 }')
    k=$(grep -vE '^ *#' "$f" | awk '/^  result:[[:space:]]*$/ { on = 1; has = 0; next } /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { if (on && !has) c++; on = 0 } on && /^    name:/ { has = 1 } END { if (on && !has) c++; print c + 0 }')
    case $(basename "$f") in
        "${wf_checks}" | "${wf_queue}") [ "$n" -eq 1 ] && [ "$k" -eq 0 ] || fail "$(basename "$f") has not exactly one job named result ($n named, $k by its key)" ;;
        *) [ "$n" -eq 0 ] && [ "$k" -eq 0 ] || fail "$(basename "$f") has a job named result: it would satisfy main's required check" ;;
    esac
done
# the workflow's jobs of the old required checks are renamed with them: nothing but gate.yml's join is named gate, and nothing else is named result
# tools/pr_result.sh, the verdict of pr.yml's result
presult() {   # presult ENV...: pr_result.sh's status in $rc, its words in $out
    out=$(env -u EVENT -u REF -u CHANGES -u LINUX -u WINDOWS -u DOCS -u OWNER_OK -u DOCS_ONLY "$@" sh "$repo/tools/pr_result.sh" 2>&1)
    rc=$?
}
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 0 ] || fail "a pull request with every job green is red (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=success OWNER_OK=success
[ $rc -eq 0 ] || fail "a docs-only pull request is red (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=skipped WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a skipped linux job passed for a pull request that is not docs-only (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=failure DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a red windows passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=failure
[ $rc -eq 1 ] || fail "a pull request that carries needs-owner passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=success OWNER_OK=failure
[ $rc -eq 1 ] || fail "a docs-only pull request that carries needs-owner passed (status $rc): $out"
presult EVENT=pull_request CHANGES=failure DOCS_ONLY= LINUX=skipped WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a failed changes job passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=cancelled WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a cancelled linux job passed (status $rc): $out"
presult EVENT=push REF=refs/heads/some-branch CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "a branch push (linux only) is red (status $rc): $out"
presult EVENT=push REF=refs/heads/some-branch CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "a branch push that ran windows passed (a job ran that should not have) (status $rc): $out"
presult EVENT=push REF=refs/heads/main CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "a push to main with linux and windows green is red (status $rc): $out"
presult EVENT=push REF=refs/heads/main CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "a push to main without windows passed (status $rc): $out"
presult EVENT=workflow_dispatch REF=refs/heads/x CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "a run by hand with linux and windows green is red (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request that ran linux passed: the jobs must match what the plan said (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=failure OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request whose docs tests failed passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request whose docs tests were skipped passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=success OWNER_OK=success
[ $rc -eq 1 ] || fail "a pull request with code that ran the docs job passed: the jobs must match what the plan said (status $rc): $out"
has "$gate" "run-name: \${{ (github.event_name == 'schedule' || inputs.full) && '${t_gate_full}' || 'Gate' }}"
has "$gate" "FULL: \${{ github.event_name == 'schedule' || inputs.full }}"
has "$gate" 'sh tools/gate_plan.sh >> "${GITHUB_OUTPUT:?}"'
has "$gate" 'a queue group that changes only docs runs only the docs tests'
has "$gate" 'nothing ran but the docs tests: the group changes only docs'
has "$gate" 'ctest --test-dir build -L docs'
grep -q "needs\.plan\.outputs\.run == 'false'" "$gate" || fail "the docs job does not run on the plan's run=false"
# the ctest label `docs` is the tests that read a docs path (*.md, docs/, notes/): the set is named in CMakeLists.txt, and a test that reads one must be in it
has "$repo/CMakeLists.txt" 'set(TNFS_DOCS_TESTS check_release_notes readme_wording profile_tables profile_tables_sabotage docs_modding)'
has "$gate" 'test "$n" = 5 || { echo "the docs label has $n tests, not 5"; exit 1; }'   # the job counts the label's tests: the set's size
[ "$(sed -n 's/^set(TNFS_DOCS_TESTS \(.*\))$/\1/p' "$repo/CMakeLists.txt" | wc -w | tr -d ' ')" = 5 ] || fail "the docs label's set is not 5 tests: change the number in gate.yml's job docs"
for t in check_release_notes readme_wording profile_tables profile_tables_sabotage docs_modding; do
    grep -qE "add_test\(NAME $t " "$repo/CMakeLists.txt" || fail "the docs label names $t, which CMakeLists.txt does not register"
done
for f in $(cd "$repo" && for g in tests/*.sh tests/*.py; do grep -vE '^[[:space:]]*#' "$g" | grep -qE '(^|[^A-Za-z_.])(README\.md|RELEASE_NOTES\.md|docs/[A-Za-z0-9_.-]+\.md)' && echo "$g"; done); do   # a script that reads a docs file (not one that names it in a comment) is in the label
    case $f in tests/gate_nightly*.sh | tests/check_release_notes.sh | tests/docs_modding.sh | tests/readme_wording.py | tests/profile_tables.py | tests/content_menus.sh | tests/mod_install.sh) ;; *) fail "$f names a docs file: add its test to the docs label (CMakeLists.txt) and to this check" ;; esac
done
has "$gate" "runner: \${{ fromJSON(needs.plan.outputs.runners) }}"
has "$gate" "uses: ./.github/workflows/${wf_build_test}"
has "$gate" "needs: [plan, test, test-macos, pictures, pictures-intel, packages, docs]"
has "$gate" 'sh tools/gate_base.sh >> "${GITHUB_ENV:?}"'
has "$gate" 'ref=${RUNNER_TEMP:?}/ref/build/tnfs'
has "$gate" '[ "${{ github.event_name }}" = schedule ] && [ "${{ needs.plan.outputs.run }}" = false ]'
# an option read straight from the inputs would be empty on the schedule
direct=$(grep -nE 'inputs\.(macos|leaks)' "$gate" | grep -vE '^[0-9]+: *#' | grep -vE '^[0-9]+: +(MACOS|LEAKS):' || true)
[ -z "$direct" ] || fail "${wf_gate} reads an option past the plan: $direct"
# every job that does work waits for the plan's word
for job in test test-macos pictures pictures-intel packages; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    if: .*needs\.plan\.outputs\.run == .true./ { found = 1 } END { exit !found }' "$gate" ||
        fail "${wf_gate}'s job $job does not wait for needs.plan.outputs.run"
done
grep -q 'secrets: inherit' "$gate" && fail "${wf_gate} hands its secrets to a called workflow"
# the leak step edits tracked files: a "nix develop" whose output is searched for compiler warnings must not add its own "warning: Git tree ... is dirty" to it
dirty=$(grep -n 'nix develop .*tee build\.log' "$gate" | grep -v -- '--no-warn-dirty' || true)
[ -z "$dirty" ] || fail "${wf_gate}'s build log would hold nix's dirty-tree warning: $dirty"
has "$bt" "  workflow_call:"
# a run picks its platforms: three inputs, each on unless turned off (the Gate's call and the candidate's dispatch give none, so they build all three), a job per platform that
# runs only when its input is on after a check that at least one is
for platform in linux macos windows; do
    [ "$(awk -v p="      $platform:" '$0 == p { f = 1; next } f && /default:/ { print $2; f = 0 }' "$bt" | sort -u)" = true ] || fail "${wf_build_test}'s $platform input does not default to true in both triggers"
    [ "$(grep -c "^      $platform:\$" "$bt")" = 2 ] || fail "${wf_build_test}'s $platform input is not in both workflow_call and workflow_dispatch"
    awk -v job="  $platform:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: select$/ { n = 1 } on && /^    if: inputs\.'"$platform"'$/ { i = 1 } END { exit !(n && i) }' "$bt" ||
        fail "${wf_build_test}'s job $platform does not wait for select and run only on inputs.$platform"
done
has "$bt" "No platform is selected: turn on linux, macos or windows"
bad=$(grep -nE 'environment:|cd-data|secrets\.' "$bt" || true)
[ -z "$bad" ] || fail "${wf_build_test}, called by the Gate, holds the data's names: $bad"
has "$rel" 'sh tools/gate_release_green.sh "$GITHUB_SHA"'
awk '/^  on-main:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: read/ { p = 1 } on && /gate_release_green\.sh/ { g = 1 } END { exit !(p && g) }' "$rel" ||
    fail "${wf_release}'s job on-main does not ask for the commit's green runs with 'actions: read'"

# the queue's speed (2026-12-03): a red Gate job in the queue cancels the run at once (both test jobs, with the right to cancel and nothing more), only in the queue
for job in test test-macos; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      actions: write/ { w = 1 } on && /if: failure\(\) && github.event_name == .merge_group.$/ { i = 1 } on && /run: gh run cancel "\$RUN" -R "\$REPO"/ { c = 1 } END { exit !(w && i && c) }' "$gate" ||
        fail "${wf_gate}'s job $job does not cancel the run when it fails in the queue"
done
[ "$(grep -c 'actions: write' "$gate")" -eq 2 ] || fail "${wf_gate} grants actions: write outside its two test jobs"
# listed flaky tests get one more try in the Gate's shards and in Checks' Linux job, never more
has "$gate" "|| { [ \"\${{ matrix.build }}\" = release ] && sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest; }"
has "$gate" "|| { [ \"\${{ matrix.build }}\" = tests ] && sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt ctest; }"
[ "$(grep -c 'sh tools/ctest_retry_once.sh' "$gate")" -eq 2 ] || fail "${wf_gate} retries flaky tests somewhere else than the release and tests shards"
has "$chk" "|| sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest"
# Checks' macOS job runs only by hand and on main: in a pull request or a queue group it took the macOS slots the Gate waits for (the Gate's macOS shards cover it)
has "$chk" "(github.event_name == 'workflow_dispatch' || (github.event_name == 'push' && github.ref == 'refs/heads/main'))"

# the long net_* loopback scripts (tests/ci/queue-skip-macos-asan.txt) are left out of the Linux shards of a queue group (gate.yml) and of Validate's macOS shards, and only of those: macOS
# release, a push to gate-candidate, the night and a run by hand run every test. The list names tests that exist, net_* ones, that cost 60 s or more on those runners.
skiplist="$repo/tests/ci/queue-skip-macos-asan.txt"
mac=$repo/.github/workflows/${wf_macos_main}
[ -f "$skiplist" ] || fail "no tests/ci/queue-skip-macos-asan.txt"
for name in $(grep -v '^[[:space:]]*#' "$skiplist"); do
    case $name in net_*) ;; *) fail "the macOS skip list names $name: not a net_ test" ;; esac
    awk -v n="$name" '$2 == n && $1 + 0 >= 60 { f = 1 } END { exit !f }' "$repo/tests/ci/costs-macos-asan.txt" || fail "$name is not in costs-macos-asan.txt at 60 s or more"
done
# gate.yml's Linux shards (release and ASan) leave out the tests labelled slow (tests/ci/costs-release.txt, 50 s and more) in a queue group that does not touch the network (the plan's slow output), and
# never otherwise; the skip list is no longer gate.yml's (nor its macOS job's, which never skips)
[ "$(grep -v '^ *#' "$gate" | grep -c 'queue-skip-macos-asan')" -eq 0 ] || fail "${wf_gate} still names the skip list"
has "$gate" 'slow: ${{ steps.plan.outputs.slow }}'
has "$gate" 'if [ "${{ github.event_name }}" = merge_group ] && [ "${{ needs.plan.outputs.slow }}" != true ]; then'
has "$gate" 'ctest --test-dir build -N -L slow | sh tools/ci_slow_costs.sh'
has "$gate" '${noslow:+-LE slow}'
# the Linux shards come from the plan (8 sanitizer shards in a queue group, 5 release + 12 sanitizer otherwise), and the build's flags from a step, not from the matrix
has "$gate" 'matrix: ${{ fromJSON(needs.plan.outputs.matrix'
has "$gate" 'matrix: ${{ steps.plan.outputs.matrix }}'
has "$gate" 'flags=(-DCMAKE_BUILD_TYPE=Release)'
has "$gate" '"${flags[@]}"'
awk '/^  test:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /matrix\.cmake/ { f = 1 } END { exit f }' "$gate" || fail "${wf_gate}'s job test still reads matrix.cmake"
awk '/^  test:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /ci_slow_costs/ { f = 1 } END { exit !f }' "$gate" || fail "${wf_gate}'s job test does not use the slow label"
# the helper: the costs less the tests the label names, the notes kept
printf '10 a_one\n20 net_a\n# note\n30 net_b-1\n' > "$work/costs_s"
printf '  Test #1: net_a\n  Test  #22: net_b-1\n\nTotal Tests: 2\n' | sh "$repo/tools/ci_slow_costs.sh" "$work/costs_s" "$work/costs.slow" || fail "ci_slow_costs.sh failed"
[ "$(cat "$work/costs.slow")" = "$(printf '10 a_one\n# note')" ] || fail "ci_slow_costs.sh left these costs: $(cat "$work/costs.slow")"
[ "$(grep -v '^ *#' "$mac" | grep -c 'queue-skip-macos-asan')" -eq 0 ] || fail "${wf_macos_main} runs no test, so it has no skip list"
# the helper: the regex of the names, the costs less them (a comment kept), nothing for an empty list, a refusal for a name that is a pattern
printf '10 a_one\n20 net_b\n# note\n30 net_c\n' > "$work/costs"
printf '# a note\nnet_b\n\nnet_c\n' > "$work/list"
out=$(sh "$repo/tools/ci_queue_skip.sh" "$work/list" "$work/costs" "$work/costs.out")
[ "$out" = '^(net_b|net_c)$' ] || fail "ci_queue_skip.sh printed '$out'"
[ "$(cat "$work/costs.out")" = "$(printf '10 a_one\n# note')" ] || fail "ci_queue_skip.sh left these costs: $(cat "$work/costs.out")"
printf '# nothing\n' > "$work/empty"
out=$(sh "$repo/tools/ci_queue_skip.sh" "$work/empty" "$work/costs" "$work/costs.all")
[ -z "$out" ] && cmp -s "$work/costs" "$work/costs.all" || fail "ci_queue_skip.sh with an empty list printed '$out' or changed the costs"
printf 'net_.*\n' > "$work/bad"
sh "$repo/tools/ci_queue_skip.sh" "$work/bad" "$work/costs" "$work/costs.bad" > /dev/null 2>&1 && fail "ci_queue_skip.sh took a pattern for a test name"

# macOS leaves the queue (2026-12-03, notes/ci-redesign-2026-12-03.md): the group runs on Linux, so no macOS job (the tests, the Intel pictures) runs for merge_group and the job gate expects them
# skipped there, and success everywhere else
has "$gate" "    if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'"
[ "$(grep -c "if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'" "$gate")" -eq 2 ] || fail "${wf_gate}: test-macos and pictures-intel do not both wait for the plan's macos"
has "$gate" '[ "${{ github.event_name }}" != merge_group ] || want=skipped'
has "$gate" 'test "${{ needs.pictures-intel.result }}" = "$want"'
has "$gate" 'test "${{ needs.test-macos.result }}" = "$want"'
# macos-main.yml: every push to main (and by hand), one run at a time (the run in progress is never cancelled: with every landing cancelling it, no run finished on main), the CD data from main's environment and always deleted, an issue when it is red
mac_on=$(grep -v '^ *#' "$mac" | awk '/^on:$/ { on = 1; next } /^[a-z]/ { on = 0 } on')
[ "$mac_on" = "$(printf '  push:\n    branches: [main]\n  workflow_dispatch:')" ] || fail "${wf_macos_main} runs on something else than a push to main and a run by hand: $mac_on"
has "$mac" "  group: macos-main"
grep -v '^ *#' "$mac" | grep -qE '^  cancel-in-progress: *true' && fail "${wf_macos_main} cancels the run in progress: a landing every half hour would cancel every run and none would finish"
grep -v '^ *#' "$mac" | grep -qE '^  cancel-in-progress: *false' || fail "${wf_macos_main} has no cancel-in-progress: false"
# it builds both macOS configurations and saves their ccache, and nothing else: no test, no CD data, no secret, no issue (the night's Gate and Validate are where macOS is tested)
grep -v '^ *#' "$mac" | grep -qE 'environment:|cd-data|secrets\.|ctest|issues: write' && fail "${wf_macos_main} still tests, reads the CD data or a secret, or opens an issue"
has "$mac" "    runs-on: macos-15"
has "$mac" "        build: [sanitizers, tests]"
has "$mac" "      - name: Restore the ccache"
has "$mac" "      - name: Save the ccache"
has "$mac" "          key: ccache-macos-15-\${{ matrix.cache }}-\${{ github.sha }}"
awk '/^      - name: Build$/ { b = 1; next } b && /actions\/cache\/save/ { ok = 1; exit } END { exit !ok }' "$mac" || fail "${wf_macos_main} does not save the ccache after the build"
grep -v '^ *#' "$mac" | grep -qE '^  gate:|name: gate$' && fail "${wf_macos_main} has a job named gate: the check main requires is ${wf_gate}'s"
has "$rel" "Validate"
# the fake gh of the night's issue (red_issue.sh): its calls go to $W/asked
cat > "$work/gh_issue" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
case "$*" in
"run list"*) [ -z "${FAKE_LAST:-}" ] || echo "$FAKE_LAST" ;;
"issue list"*) [ -z "${FAKE_OPEN:-}" ] || echo "$FAKE_OPEN" ;;
"run view"*)   # FAKE_JOBS_JSON: the run's jobs as JSON, filtered with the -q the script gave (jq); FAKE_JOBS: lines as that filter would print
    if [ -n "${FAKE_JOBS_JSON:-}" ]; then
        q= prev=
        for a in "$@"; do [ "$prev" = -q ] && q=$a; prev=$a; done
        printf '%s' "$FAKE_JOBS_JSON" | jq -r "$q"
    elif [ -n "${FAKE_JOBS:-}" ]; then printf '%s\n' "$FAKE_JOBS"; fi ;;
esac
SH
chmod +x "$work/gh_issue"

# windows-pictures.yml: callable only (the Nightly calls it), the CD data from the environment cd-data and its action first, nothing uploaded, nothing printed but the checks' own lines,
# the CD data deleted in a step that always runs, no job named gate
wp=$repo/.github/workflows/windows-pictures.yml
[ -f "$wp" ] || fail "no .github/workflows/windows-pictures.yml"
has "$wp" 'name: Windows pictures'
has "$wp" '  workflow_call:'
[ "$(grep -v '^ *#' "$wp" | grep -cE '^  (push|pull_request|pull_request_target|merge_group|schedule|workflow_dispatch):')" -eq 0 ] || fail "windows-pictures.yml has a trigger of its own: it is only called"
has "$wp" 'environment: cd-data'
has "$wp" 'runs-on: windows-2025'
has "$wp" 'uses: ./.github/actions/cd-data'
awk '/uses: .\/.github\/actions\/cd-data/ { c = 1 } /msys2\/setup-msys2/ { if (!c) exit 1 }' "$wp" || fail "windows-pictures.yml runs a third-party action before the step that holds the key"
grep -v '^ *#' "$wp" | grep -qE 'upload-artifact|actions/cache/save|--output-on-failure|ctest|-VV|CTEST_OUTPUT_ON_FAILURE' && fail "windows-pictures.yml uploads, saves a cache or prints test output: the repository is public"
awk '/name: Delete the CD data/ { on = 1 } on && /if: always\(\)/ { a = 1 } on && /rm -rf .*GITHUB_WORKSPACE.*\/original/ { r = 1 } END { exit !(a && r) }' "$wp" || fail "windows-pictures.yml does not delete original/ in a step that always runs"
has "$wp" 'sh tools/gate_pictures.sh '
[ "$(grep -cE '^  gate:|name: gate$' "$wp")" -eq 0 ] || fail "windows-pictures.yml has a job named gate: main's required check is ${wf_gate}'s"

# validate.yml: by hand only, the plan decides, `slow` is off by default, the Macs run the CD's tests in 2 shards, Windows builds and tests, and `result` sums them up; no job is named gate
val=$repo/.github/workflows/${wf_validate}
[ -f "$val" ] || fail "no .github/workflows/${wf_validate}"
has "$val" 'name: Validate'
has "$val" "run-name: \${{ inputs.slow && '${t_validate_slow}' || 'Validate' }}"
has "$val" 'SLOW: ${{ inputs.slow }}'
has "$val" 'workflow_dispatch:'
has "$val" 'workflow_call:'
has "$val" 'group: validate-${{ github.event_name }}-${{ github.sha }}'
awk '/^  workflow_call:$/ { on = 1 } on && /default: true/ { f = 1 } END { exit !f }' "$val" || fail "${wf_validate}'s call from the Nightly does not have slow on by default"
[ "$(grep -v '^ *#' "$val" | grep -cE '^  (push|pull_request|pull_request_target|merge_group|schedule):')" -eq 0 ] || fail "${wf_validate} starts on an event other than a run by hand"
awk '/^      slow:$/ { on = 1 } on && /default: false/ { f = 1 } END { exit !f }' "$val" || fail "${wf_validate}'s slow input is not off by default"
has "$val" 'sh tools/validate_plan.sh >> "${GITHUB_OUTPUT:?}"'
has "$val" "if: needs.plan.outputs.run == 'true'"
has "$val" 'shard: [1, 2]'
has "$val" 'environment: cd-data'
has "$val" 'runs-on: windows-2025'
has "$val" 'name: validate · result'
has "$val" 'sh tools/ci_queue_skip.sh tests/ci/queue-skip-macos-asan.txt'
[ "$(grep -cE '^  gate:|name: gate$' "$val")" -eq 0 ] || fail "${wf_validate} has a job named gate: main's required check is ${wf_gate}'s"

# the label `slow` (CMakeLists.txt): from the 50 s lines of the release costs file, only for tests that exist; both costs files are configure dependencies
cm=$repo/CMakeLists.txt
has "$cm" 'APPEND PROPERTY LABELS slow'
has "$cm" 'file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/costs-release.txt"'
has "$cm" 'APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS'
has "$cm" 'tests/ci/costs-asan.txt"'
has "$cm" '[A-Za-z0-9_.-]+'
has "$cm" 'tnfs_cost_whole GREATER_EQUAL 50'
has "$cm" 'if(TEST ${t})'

# the night's issue (red_issue.sh, KIND=night, the only kind: macos-main.yml opens none, tools/macos_main_issue.sh is gone; from gate.yml's job night-report): the date in the title, the failed jobs, the commits since the last green full Gate, the owner line, nobody @-mentioned;
# a comment on the open one when a night is red again; no issue for a date or a commit that is not one
gate=$repo/.github/workflows/${wf_gate}
night() {   # night ENV...: red_issue.sh KIND=night on $sha; its status in $rc, its output in $out
    rm -f "$work/asked"
    out=$(cd "$repo" && env W="$work" GH="$work/gh_issue" KIND=night SHA=$sha RUN_ID=4242 DATE=2026-12-05 RUN_URL=https://example.invalid/run/2 REPO=o/r "$@" sh "$repo/tools/red_issue.sh" 2>&1)
    rc=$?
}
night FAKE_JOBS='- gate · sanitizers · shard 4'
[ $rc -eq 0 ] && grep -q '^issue create ' "$work/asked" && grep -qF -e "--title The night's full Gate is red on 2026-12-05" "$work/asked" || fail "a red night did not open an issue (status $rc): $out $(cat "$work/asked")"
grep -qF -e '- gate · sanitizers · shard 4' "$work/asked" && grep -qF -e 'owner: the maintainers assign' "$work/asked" || fail "the night's issue does not name the failed job and the owner: $(cat "$work/asked")"
grep -q '@' "$work/asked" && fail "the night's issue mentions someone with @: $(grep '@' "$work/asked")"
grep -qF -e ''"${wf_gate}"'' "$work/asked" && grep -qF -e 'run view 4242' "$work/asked" || fail "the night's issue did not look for the last green full Gate and the run's jobs: $(cat "$work/asked")"
if command -v jq > /dev/null 2>&1; then   # the filter itself: a failed job, a cancelled one marked, a passed one left out
    night FAKE_JOBS_JSON='{"jobs":[{"name":"A job","conclusion":"failure"},{"name":"B mac","conclusion":"cancelled"},{"name":"C ok","conclusion":"success"}]}'
    grep -qF -e '- A job' "$work/asked" && grep -qF -e '- B mac (cancelled)' "$work/asked" && ! grep -qF -e 'C ok' "$work/asked" ||
        fail "the night's issue does not list a failed and a cancelled job and only those: $(cat "$work/asked")"
fi
night
grep -qF -e 'could not be listed' "$work/asked" || fail "a night whose jobs cannot be listed did not say so: $(cat "$work/asked")"
night FAKE_OPEN=9
[ $rc -eq 0 ] && grep -q '^issue comment 9 ' "$work/asked" && ! grep -q '^issue create' "$work/asked" || fail "a second red night did not add to the open issue (status $rc): $out $(cat "$work/asked")"
night DATE=5-12-2026
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a date that is not YYYY-MM-DD was taken (status $rc): $out"
night KIND=macos
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a KIND of the removed macos path was taken (status $rc): $out"
[ ! -e "$repo/tools/macos_main_issue.sh" ] || fail "tools/macos_main_issue.sh is back: nothing calls it"
# the Nightly's own issue (KIND=nightly, from nightly.yml's issue job): its own title, the last green nightly.yml run (not the Gate's), the run's failed jobs of the called workflows
night KIND=nightly FAKE_JOBS='- validate / macOS tests (cancelled)'
[ $rc -eq 0 ] && grep -q '^issue create ' "$work/asked" && grep -qF -e "--title The nightly is red on 2026-12-05" "$work/asked" || fail "a red nightly did not open its issue (status $rc): $out $(cat "$work/asked")"
grep -qF -e 'run list' "$work/asked" && grep -qF -e '-w nightly.yml' "$work/asked" && ! grep -qF -e '-w '"${wf_gate}"'' "$work/asked" || fail "the nightly's last green run is not looked up in nightly.yml: $(cat "$work/asked")"
grep -qF -e '- validate / macOS tests (cancelled)' "$work/asked" && grep -qF -e 'The nightly (' "$work/asked" || fail "the nightly's issue does not name its failed job or say what failed: $(cat "$work/asked")"
grep -qF -e 'owner: the maintainers assign' "$work/asked" || fail "the nightly's issue has no owner line"
grep -q '@' "$work/asked" && fail "the nightly's issue mentions someone with @: $(grep '@' "$work/asked")"
night KIND=nightly FAKE_OPEN=11
[ $rc -eq 0 ] && grep -q '^issue comment 11 ' "$work/asked" && ! grep -q '^issue create' "$work/asked" || fail "a second red nightly did not add to the open issue (status $rc): $out"
grep -qF -e 'The nightly is red in:title' "$work/asked" || fail "the nightly looks for the open issue by another title: $(cat "$work/asked")"
night KIND=nightly NIGHTLY_WORKFLOW=other.yml
grep -qF -e '-w other.yml' "$work/asked" || fail "NIGHTLY_WORKFLOW is not used: $(cat "$work/asked")"
night KIND=nightly DATE=5-12-2026
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a nightly's date that is not YYYY-MM-DD was taken (status $rc): $out"
night SHA=xyz
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a night's commit that is no hash was taken (status $rc): $out"

# the Nightly (nightly.yml): the only schedule of the night. gate.yml, nightly-checks.yml and validate.yml are called by it and have none of their own; each can still be run by hand
nchk=$repo/.github/workflows/${wf_nchecks}
ngt=$repo/.github/workflows/${wf_nightly}
for f in "$gate" "$nchk" "$val"; do
    has "$f" '  workflow_call:'
    grep -v '^ *#' "$f" | grep -q '^  schedule:' && fail "$(basename "$f") has a schedule of its own: the Nightly calls it"
done
has "$ngt" 'name: Nightly'
has "$ngt" "    - cron: '17 5 * * *'"
for call in gate nightly-checks validate; do has "$ngt" "    uses: ./.github/workflows/$call.yml"; done
for call in full-gate checks validate; do passes "$ngt" "$call" || fail "nightly.yml's job $call does not pass CD_AGE_KEY and CD_REPO_TOKEN by name (and only them)"; done
grep -v '^ *#' "$ngt" | grep -q 'secrets: inherit' && fail "nightly.yml hands every secret to a call"
has "$ngt" '      full: true'
has "$ngt" '      leaks: true'
has "$ngt" '      slow: true'
has "$ngt" 'sh tools/gate_full_green.sh "$GITHUB_SHA"'
# the called jobs' permissions: gate.yml's jobs ask for actions: write; issues: write is the issue job's alone
awk '/^  full-gate:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: write/ { f = 1 } END { exit !f }' "$ngt" || fail "nightly.yml's call of gate.yml does not grant actions: write"
[ "$(grep -v '^ *#' "$ngt" | grep -c 'issues: write')" -eq 1 ] || fail "nightly.yml grants issues: write outside its issue job"
awk '/^  issue:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs: \[result\]/ { n = 1 } on && /github.event_name == .schedule./ { s = 1 } on && /needs.result.result == .failure/ { f = 1 } on && /issues: write/ { w = 1 } on && /KIND: nightly/ { k = 1 } on && /tools\/red_issue.sh/ { t = 1 } END { exit !(n && s && f && w && k && t) }' "$ngt" || \
    fail "nightly.yml's job issue does not open the issue when the night fails (needs: [result], schedule only, failure or cancelled, issues: write, KIND: nightly, tools/red_issue.sh)"
[ "$(grep -c 'night-report' "$gate")" -eq 0 ] || fail "gate.yml still has the night-report job: the Nightly's issue job does it for the whole night"

# its job windows-cd has the CD's data: the environment cd-data and the action first, no upload, no test output, no cache save, original/ deleted in an always() step, ctest's own lines
wcd=$(awk '/^  windows-cd:$/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$val")
[ -n "$wcd" ] || fail "validate.yml has no job windows-cd"
printf '%s\n' "$wcd" | grep -qF 'environment: cd-data' || fail "validate.yml's windows-cd does not take the environment cd-data"
printf '%s\n' "$wcd" | grep -qF 'uses: ./.github/actions/cd-data' || fail "validate.yml's windows-cd does not use the action cd-data"
printf '%s\n' "$wcd" | awk '/uses: .\/.github\/actions\/cd-data/ { c = 1 } /msys2\/setup-msys2/ { if (!c) exit 1 }' || fail "validate.yml's windows-cd runs a third-party action before the step that holds the key"
printf '%s\n' "$wcd" | grep -v '^ *#' | grep -qE 'upload-artifact|actions/cache/save|--output-on-failure|-VV?( |$)|CTEST_OUTPUT_ON_FAILURE|LastTest' && fail "validate.yml's windows-cd uploads, saves a cache or prints test output: the repository is public"
printf '%s\n' "$wcd" | awk '/name: Delete the CD data/ { on = 1 } on && /if: always\(\)/ { a = 1 } on && /rm -rf .*GITHUB_WORKSPACE.*\/original/ { r = 1 } END { exit !(a && r) }' || fail "validate.yml's windows-cd does not delete original/ in a step that always runs"
case $wcd in *'sh tools/ci_skipped_parts.sh build tests/ci/skipped-parts.txt windows'*) ;; *) fail "validate.yml's windows-cd does not check the skipped parts" ;; esac
# windows-cd is part of `result` (a red one turns the Validate run red), and has no continue-on-error: that would hide it
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs:.*windows-cd/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not wait for windows-cd"
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs\.windows-cd\.result.*= success/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not require windows-cd to be green"
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs\.windows-cd\.result.*= skipped/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not expect windows-cd skipped when the plan skips the jobs"
printf '%s\n' "$wcd" | grep -qE '^    continue-on-error:' && fail "validate.yml's windows-cd has continue-on-error: it is in result, so a red one must show"

[ "$failures" -eq 0 ] && echo "gate_nightly: ok"
exit "$failures"
