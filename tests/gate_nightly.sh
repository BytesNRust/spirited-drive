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
sha=1111111111111111111111111111111111111111

# the made-up gh: notes what it was asked; prints the titles of the green runs it was given
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
[ -z "${FAKE_TITLES:-}" ] || printf '%s\n' "$FAKE_TITLES"
SH
chmod +x "$work/gh"

green() {   # green SHA ENV...: gate_full_green.sh; its status in $rc, its output in $out
    s=$1; shift
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh" "$@" sh "$repo/tools/gate_full_green.sh" "$s" 2>&1)
    rc=$?
}
green $sha "FAKE_TITLES=Gate · full"
[ $rc -eq 0 ] || fail "a green full run is status $rc: $out"
for word in "run list" "gate.yml" "--branch main" "--commit $sha" "--status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
green $sha FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "a green run that was not full counts (status $rc): $out"
green $sha FAKE_TITLES=
[ $rc -eq 1 ] || fail "no run at all is status $rc: $out"
green $sha FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
green abc123 "FAKE_TITLES=Gate · full"
[ $rc -eq 2 ] && [ ! -f "$work/asked" ] || fail "a short hash was asked about (status $rc): $out"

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
says run=true full=false macos=false leaks=false "$arm"
[ "$(printf '%s\n' "$out" | wc -l)" -eq 5 ] || fail "the plan prints more than its five lines (they go to GITHUB_OUTPUT): $out"
[ ! -f "$work/asked" ] || fail "a run by hand asked whether it may be skipped"
plan EVENT=workflow_dispatch FULL=false MACOS=true LEAKS=true
says run=true full=false macos=true leaks=true "$arm"
plan EVENT=workflow_dispatch FULL=true MACOS=false LEAKS=false "FAKE_TITLES=Gate · full"
says run=true full=true macos=true leaks=true "$both"   # by hand it runs even when the commit is green: that is how a red night is cleared
plan EVENT=schedule FULL=true MACOS= LEAKS= FAKE_TITLES=
says run=true full=true macos=true leaks=true "$both"
plan EVENT=schedule FULL=true "FAKE_TITLES=Gate · full"
says run=false full=true
plan EVENT=schedule FULL=true FAKE_GH_FAILS=1
says run=true   # not known: run it, never skip on a doubt

# what a release asks of the tagged commit (gate_release_green.sh): a green Gate (a candidate's, or a full one on main) and a green Checks run by hand (Windows and macOS)
cat > "$work/gh_rel" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case "$*" in
*"-w nightly-checks.yml"*) [ -z "${FAKE_CHECKS_NIGHT:-}" ] || echo "$FAKE_CHECKS_NIGHT" ;;
*"-w checks.yml"*) echo "${FAKE_CHECKS:-0}" ;;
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
for word in "-w gate.yml --branch gate-candidate -e push --commit $sha --status success" "-w checks.yml -e workflow_dispatch --commit $sha --status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning with no red night: $out"
release FAKE_CHECKS=1 "FAKE_TITLES=Gate · full"
[ $rc -eq 0 ] || fail "a green full Gate on the commit does not count (status $rc): $out"
release FAKE_CHECKS=1 FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "released with no green Gate (status $rc): $out"
release FAKE_CANDIDATE=1
[ $rc -eq 1 ] || fail "released with no green Checks (status $rc): $out"
release FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=failure 123 abcdef"
[ $rc -eq 0 ] || fail "a red night blocks the release (status $rc): $out"
printf '%s\n' "$out" | grep -q '::warning::.*full Gate.*failure.*123' || fail "a red night is not said: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=success 124 abcdef"
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning for a green night: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_CHECKS_NIGHT=failure 125 abcdef"
[ $rc -eq 0 ] || fail "red Nightly Checks block the release (status $rc): $out"
printf '%s\n' "$out" | grep -q '::warning::.*Nightly Checks.*failure.*125' || fail "red Nightly Checks are not said: $out"
release FAKE_CANDIDATE= FAKE_CHECKS=1
[ $rc -eq 2 ] || fail "an answer that is no count passed for a green Gate (status $rc): $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for green Checks (status $rc): $out"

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
else
    echo "note: no git: the reference's cases were not run"
fi

# the workflows
gate=$repo/.github/workflows/gate.yml
rel=$repo/.github/workflows/release.yml
bt=$repo/.github/workflows/build-test.yml
has() { grep -qF -e "$2" "$1" || fail "$(basename "$1") has no '$2'"; }
has "$gate" "  schedule:"
has "$gate" "run-name: \${{ (github.event_name == 'schedule' || inputs.full) && 'Gate · full' || 'Gate' }}"
has "$gate" "FULL: \${{ github.event_name == 'schedule' || inputs.full }}"
has "$gate" 'sh tools/gate_plan.sh >> "${GITHUB_OUTPUT:?}"'
has "$gate" "runner: \${{ fromJSON(needs.plan.outputs.runners) }}"
has "$gate" "uses: ./.github/workflows/build-test.yml"
has "$gate" "needs: [plan, test, test-macos, pictures, pictures-intel, packages]"
has "$gate" 'sh tools/gate_base.sh >> "${GITHUB_ENV:?}"'
has "$gate" 'ref=${RUNNER_TEMP:?}/ref/build/tnfs'
has "$gate" '[ "${{ github.event_name }}" = schedule ] && [ "${{ needs.plan.outputs.run }}" = false ]'
# an option read straight from the inputs would be empty on the schedule
direct=$(grep -nE 'inputs\.(macos|leaks)' "$gate" | grep -vE '^[0-9]+: *#' | grep -vE '^[0-9]+: +(MACOS|LEAKS):' || true)
[ -z "$direct" ] || fail "gate.yml reads an option past the plan: $direct"
# every job that does work waits for the plan's word
for job in test test-macos pictures pictures-intel packages; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    if: .*needs\.plan\.outputs\.run == .true./ { found = 1 } END { exit !found }' "$gate" ||
        fail "gate.yml's job $job does not wait for needs.plan.outputs.run"
done
grep -q 'secrets: inherit' "$gate" && fail "gate.yml hands its secrets to a called workflow"
# the leak step edits tracked files: a "nix develop" whose output is searched for compiler warnings must not add its own "warning: Git tree ... is dirty" to it
dirty=$(grep -n 'nix develop .*tee build\.log' "$gate" | grep -v -- '--no-warn-dirty' || true)
[ -z "$dirty" ] || fail "gate.yml's build log would hold nix's dirty-tree warning: $dirty"
has "$bt" "  workflow_call:"
bad=$(grep -nE 'environment:|cd-data|secrets\.' "$bt" || true)
[ -z "$bad" ] || fail "build-test.yml, called by the Gate, holds the data's names: $bad"
has "$rel" 'sh tools/gate_release_green.sh "$GITHUB_SHA"'
awk '/^  on-main:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: read/ { p = 1 } on && /gate_release_green\.sh/ { g = 1 } END { exit !(p && g) }' "$rel" ||
    fail "release.yml's job on-main does not ask for the commit's green runs with 'actions: read'"

[ "$failures" -eq 0 ] && echo "gate_nightly: ok"
exit "$failures"
