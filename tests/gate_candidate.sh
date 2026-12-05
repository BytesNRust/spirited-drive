#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/gate_candidate.sh with a made-up GitHub (gh) and a real git over a bare repository in a scratch folder: it pushes the hash to gate-candidate, runs the Gate there with the
# current main as its base, and says GREEN only for a successful run of that hash in which every job took the CD data. No network, no CD data.
# usage: gate_candidate.sh REPO
set -u
repo=${1:?usage: gate_candidate.sh REPO}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) &&
    wf_checks=$(name checks_workflow) &&
    wf_build_test=$(name build_test_workflow) || { echo "gate_candidate: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
export wf_gate wf_checks wf_build_test   # the made-up gh below reads them
command -v git >/dev/null || { echo "skip: no git"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

git init -q --bare "$work/origin.git"
# the made-up GitHub starts the Gate's run when a push brings gate-candidate a commit: $work/ran holds it (a push that changes nothing runs no hook)
printf '#!/bin/sh\nwhile read -r old new ref; do [ "$ref" != refs/heads/gate-candidate ] || case $new in *[!0]*) echo "$new" > "%s/ran" ;; esac; done\n' "$work" > "$work/origin.git/hooks/post-receive"
chmod +x "$work/origin.git/hooks/post-receive"
git init -q -b main "$work/clone"
cd "$work/clone" || exit 1
git remote add origin "$work/origin.git"
git commit -q --allow-empty -m base && git push -q origin main
base=$(git rev-parse HEAD)
mkdir -p tests/ci
printf '# a comment\nlinux editor_real_workspace_ansx\nmacos editor_real_workspace_ansx\n' > tests/ci/skipped-tests.txt
printf 'linux tests 9\nlinux sanitizers 9\nmacos tests 9\nmacos sanitizers 9\n' > tests/ci/test-counts.txt
git add tests/ci && git commit -q -m batch
h=$(git rev-parse HEAD)

# the made-up gh: the dispatches are noted in $work/dispatched; the Gate's run (id 7) is the push's
cat > "$work/gh" <<'SH'
#!/bin/sh
case "$1 $2" in
"workflow run") echo "$*" >> "$W/dispatched"; echo "dispatch $3" >> "$W/events"; [ "${FAKE_NO_CHECKS_DISPATCH:-}" != 1 ] || case "$*" in *"${wf_checks}"*) exit 1 ;; esac ;;
"run list")
    # GitHub's branch and event filters leave out a run that is still queued or just started (issue seen on 2026-12-02): FAKE_LAG=1 does that; the list with no filter has it
    lag=; case "$*" in *" -b "* | *" -e "*) [ "${FAKE_LAG:-}" != 1 ] || lag=1 ;; esac
    case "$*" in
    *"-w ${wf_build_test}"*)
        if [ -f "$W/ran" ] && [ "${FAKE_NO_PACK:-}" != 1 ] && [ -z "$lag" ]; then echo "9 $(cat "$W/ran")"; fi
        exit 0 ;;
    *"-w ${wf_checks}"*)
        if [ -f "$W/ran" ] && [ "${FAKE_NO_CHECKS:-}" != 1 ] && [ -z "$lag" ]; then echo "8 $(cat "$W/ran")"; fi
        exit 0 ;;
    *"-w ${wf_gate}"*) ;;
    *) exit 1 ;;
    esac
    if [ "${FAKE_LIST_FAILS_ONCE:-}" = 1 ] && [ ! -f "$W/listed" ]; then : > "$W/listed"; exit 1; fi
    [ -z "${FAKE_OLD_RUN:-}" ] || echo "5 $FAKE_OLD_RUN"
    if [ -f "$W/ran" ] && [ "${FAKE_NO_RUN:-}" != 1 ] && [ -z "$lag" ]; then echo "7 ${FAKE_SHA:-$(cat "$W/ran")}"; fi
    echo "3 0000000000000000000000000000000000000000" ;;
"run view")
    if [ "$3" = 9 ]; then
        case "$*" in
        *"--json status"*) echo completed ;;
        *"--json conclusion"*) echo "${FAKE_PACK:-success}" ;;
        *"--json jobs"*) printf '%s\n' "success	linux" "${FAKE_PACK:-success}	macos" "success	windows" ;;
        esac
        exit 0
    fi
    if [ "$3" = 8 ]; then
        case "$*" in
        *"--json status"*) echo completed ;;
        *"--json conclusion"*) echo "${FAKE_CHECKS:-success}" ;;
        *"--json jobs"*)
            mac=success; [ "${FAKE_CHECKS:-success}" = success ] || mac=$FAKE_CHECKS
            [ "${FAKE_CHECKS_NO_MAC:-}" != 1 ] || mac=skipped
            printf '%s\n' "success	linux · build + tests" "$mac	macos · build + tests" "success	windows · build + tests" ;;
        esac
        exit 0
    fi
    case "$*" in
    *"--json status"*) if [ "${FAKE_HANG:-}" = 1 ]; then echo in_progress; else echo completed; fi ;;
    *"--json conclusion"*) echo "${FAKE_CONCLUSION:-success}" ;;
    *"--json jobs"*'(.status)'*)   # where the macOS shards are: queued the first FAKE_QUEUED askings
        echo ask >> "$W/asked"
        if [ "$(wc -l < "$W/asked")" -le "${FAKE_QUEUED:-0}" ]; then at=queued; else at=in_progress; fi
        echo "$at" >> "$W/events"
        printf '%s\n' "completed	linux · tests + CD · 1/5" "in_progress	macos · sanitizers + CD · 1/3" "$at	macos · sanitizers + CD · 2/3" ;;
    *"--json jobs"*)
        left_out=skipped   # the conclusion of a job that did not run
        printf '%s\n' "success	linux · plan" "success	linux · tests + CD · 1/5" "success	linux · sanitizers + CD · 1/12"
        [ "${FAKE_NO_MACOS:-}" != 1 ] || echo "$left_out	macos · tests + CD · 2/2"
        [ "${FAKE_NO_PICTURES:-}" = 1 ] || echo "success	linux · menu pictures"
        [ "${FAKE_NO_INTEL:-}" = 1 ] || echo "success	mac-intel · menu pictures"
        [ "${FAKE_NO_MACOS:-}" = 1 ] || printf '%s\n' "success	macos · tests + CD · 1/2" "success	macos · sanitizers + CD · 1/3"
        echo "success	gate" ;;
    *--log*)
        line() { printf '%s\tx\t2026-01-01T00:00:00.0Z %s\n' "$1" "$2"; }
        shard() {   # shard JOB: what a test job's log says
            line "$1" "cd-data: unpacked"
            line "$1" "  1/9 Test  #648: editor_real_workspace_ansx .......***Skipped   0.02 sec"
            case $1 in *sanitizers*) line "$1" "100% tests passed out of ${FAKE_COUNT:-9}" ;;   # a newer ctest (macOS runners) with nothing failed
            *) line "$1" "100% tests passed, 0 tests failed out of 9" ;; esac
        }
        shard "linux · tests + CD · 1/5"
        [ -z "${FAKE_SKIP:-}" ] || line "linux · tests + CD · 1/5" "  2/9 Test  #12: $FAKE_SKIP .......***Skipped   0.02 sec"
        [ -z "${FAKE_NOT_RUN:-}" ] || line "linux · tests + CD · 1/5" "  3/9 Test  #13: $FAKE_NOT_RUN .......***Not Run   0.00 sec"
        if [ "${FAKE_NO_CD:-}" = 1 ]; then line "linux · sanitizers + CD · 1/12" "100% tests passed, 0 tests failed out of 7"
        elif [ "${FAKE_NO_SUMMARY:-}" = 1 ]; then line "linux · sanitizers + CD · 1/12" "cd-data: unpacked"
        else shard "linux · sanitizers + CD · 1/12"; fi
        [ "${FAKE_NO_MACOS:-}" = 1 ] || { shard "macos · tests + CD · 1/2"; shard "macos · sanitizers + CD · 1/3"; }
        [ -z "${FAKE_BAD_BYTES:-}" ] || printf 'linux · tests + CD · 1/5\tx\t2026-01-01T00:00:00.0Z \377\376 \303\n'
        printf 'linux · sanitizers + CD · 1/12\tx\t2026-01-01T00:00:00.0Z \033[36;1mecho cd-data: unpacked\033[0m\n'
        [ "${FAKE_NO_PICTURES:-}" = 1 ] || line "linux · menu pictures" "cd-data: unpacked"
        [ "${FAKE_NO_INTEL:-}" = 1 ] || [ "${FAKE_INTEL_NO_CD:-}" = 1 ] || line "mac-intel · menu pictures" "cd-data: unpacked" ;;
    esac ;;
esac
SH
chmod +x "$work/gh"
run() {   # run ENV... : the script on $h; its output in $out, its status in $rc
    rm -f "$work/dispatched" "$work/ran" "$work/listed" "$work/asked" "$work/events"
    out=$(env W="$work" GH="$work/gh" GATE_POLL_SECONDS=0 GATE_POLL_TRIES=3 GATE_WAIT_POLLS=3 "$@" sh "$repo/tools/gate_candidate.sh" "$h" 2>&1)
    rc=$?
}
has() { printf '%s\n' "$out" | grep -q "$@"; }   # has GREP-ARGS: the last run's output holds it
red() {   # red WORDS ENV...: not status 0, a RED line with the hash and WORDS
    words=$1; shift
    run "$@"
    [ $rc -ne 0 ] || fail "$* passed: $out"
    printf '%s\n' "$out" | grep -q "^RED $h: .*$words" || fail "no 'RED $h: ...$words' for $*: $out"
    if printf '%s\n' "$out" | grep -q '^GREEN'; then fail "$* says GREEN too: $out"; fi
}

run FAKE_NOTHING=1
[ $rc -eq 0 ] || fail "a good run is status $rc: $out"
printf '%s\n' "$out" | grep -q "^GREEN $h (linux+macos) (run 7, base $base, checks 8)$" || fail "no GREEN line with the hash, what ran, run and base: $out"
has -x "tests run: 9 tests, 9 sanitizers, 9 macos tests, 9 macos sanitizers; skipped: editor_real_workspace_ansx" || fail "no totals and skipped list: $out"
has "^NOTE: the batch changes the Gate itself: tests/ci/skipped-tests.txt" || fail "no note of a batch that changes the Gate: $out"
if grep -q "${wf_gate}" "$work/dispatched"; then fail "the Gate is dispatched, its run is the push's: $(cat "$work/dispatched")"; fi
if grep -q "${wf_build_test}" "$work/dispatched"; then fail "a batch that touches no package got a Build Test"; fi
[ "$(git -C "$work/origin.git" rev-parse gate-candidate)" = "$h" ] || fail "gate-candidate does not hold the hash"
[ "$(git -C "$work/origin.git" rev-parse main)" = "$base" ] || fail "main moved"
grep -q "${wf_checks} --ref gate-candidate" "$work/dispatched" || fail "Checks is not dispatched: $(cat "$work/dispatched")"
# the Mac's other runs are dispatched only when the Gate's macOS shards have their runners, or after a bounded while
run FAKE_QUEUED=2
[ $rc -eq 0 ] && [ "$(tr '\n' ' ' < "$work/events")" = "queued queued in_progress dispatch ${wf_checks} " ] || fail "Checks does not wait for the macOS shards: status $rc: $(cat "$work/events")"
run FAKE_QUEUED=99 GATE_SLOT_POLLS=2
[ $rc -eq 0 ] && [ "$(tr '\n' ' ' < "$work/events")" = "queued queued dispatch ${wf_checks} " ] || fail "shards that stay queued: status $rc: $(cat "$work/events")"
# GitHub's list with a branch or an event filter does not show a run that is still queued: the lists are taken with no filter but the workflow's
run FAKE_LAG=1
[ $rc -eq 0 ] && has "^GREEN $h" || fail "a queued run that the filtered lists leave out was not found: status $rc: $out"
# the same hash again: the branch holds it already, and the Gate still gets a new run
run FAKE_NOTHING=1
[ $rc -eq 0 ] || fail "a second run of the same hash: status $rc: $out"
# only the hash is given
rm -f "$work/dispatched" "$work/ran"
out=$(env W="$work" GH="$work/gh" sh "$repo/tools/gate_candidate.sh" "$h" -f macos=true 2>&1)
[ $? -eq 2 ] && [ ! -f "$work/dispatched" ] && [ ! -f "$work/ran" ] || fail "an argument after the hash was run: $out"

red "failure" FAKE_CONCLUSION=failure
red "CD data" FAKE_NO_CD=1
red "pictures" FAKE_NO_PICTURES=1
red "no successful pictures intel job" FAKE_NO_INTEL=1
red "no CD data in: mac-intel · menu pictures" FAKE_INTEL_NO_CD=1
red "skipped and not expected: some_walk" FAKE_SKIP=some_walk
red "not run: some_test" FAKE_NOT_RUN=some_test
red "no test summary in: linux · sanitizers + CD · 1/12" FAKE_NO_SUMMARY=1
red "gave up" FAKE_HANG=1
red "fewer tests than tests/ci/test-counts.txt: sanitizers ran 7, expected 9" FAKE_COUNT=7
red "no run" FAKE_NO_RUN=1
red "the macOS jobs did not run" FAKE_NO_MACOS=1
red "Checks run 8 ended in failure: macos · build + tests" FAKE_CHECKS=failure
red "no successful Checks job for macos" FAKE_CHECKS_NO_MAC=1
red "no Checks run" FAKE_NO_CHECKS=1
rm -f "$work/dispatched" "$work/ran"
out=$(env W="$work" GH="$work/gh" FAKE_NO_CHECKS_DISPATCH=1 sh "$repo/tools/gate_candidate.sh" "$h" 2>&1)
[ $? -eq 2 ] && has "Checks was not dispatched" || fail "Checks not dispatched: $out"
# a log with bytes that are no text, read in a UTF-8 locale, is still read
run FAKE_BAD_BYTES=1 LC_ALL=en_US.UTF-8
[ $rc -eq 0 ] && has -x "tests run: 9 tests, 9 sanitizers, .*" || fail "a log with odd bytes: status $rc: $out"
# an awk that fails on the tests: never GREEN
mkdir "$work/badawk"
printf '#!/bin/sh\ncase "$*" in *allowed*) exit 2 ;; esac\nexec %s "$@"\n' "$(command -v awk)" > "$work/badawk/awk"
chmod +x "$work/badawk/awk"
red "awk failed" "PATH=$work/badawk:$PATH"
# the first list of runs fails while an earlier run of the same hash is there: nothing is pushed or run, the old run is not taken
run FAKE_LIST_FAILS_ONCE=1 FAKE_OLD_RUN="$h" FAKE_NO_RUN=1
[ $rc -eq 2 ] && [ ! -f "$work/dispatched" ] || fail "a failed first list: status $rc: $out"
if has "^GREEN"; then fail "an old run of the same hash is GREEN: $out"; fi
run FAKE_NOTHING=1
red "no run" FAKE_SHA=1111111111111111111111111111111111111111

# a batch that touches what the packages are made of gets Build Test, and it must be green
first=$h
mkdir -p tools && echo x > tools/package_x.sh && git add tools && git commit -q -m packages
h=$(git rev-parse HEAD)
run FAKE_NOTHING=1
[ $rc -eq 0 ] && has "^GREEN $h (linux+macos) (run 7, base $base, checks 8, packages 9)$" || fail "a packaging batch: status $rc: $out"
grep -q "${wf_build_test} --ref gate-candidate" "$work/dispatched" || fail "no Build Test dispatched: $(cat "$work/dispatched")"
red "Build Test run 9 ended in failure: macos" FAKE_PACK=failure
red "no Build Test run" FAKE_NO_PACK=1
h=$first

# menus meant to differ are a commit's line, and the GREEN line says them
first=$h
git commit -q --allow-empty -m menus -m "Expected-Menus: content game-mode" -m "Co-Authored-By: t <t@t>"   # a paragraph after it, as the commits have
h=$(git rev-parse HEAD)
run FAKE_NOTHING=1
has " expected menus: content game-mode$" || fail "the expected menus are not said: $out"
h=$first

# a hash that is not ahead of main is not run at all
rm -f "$work/dispatched"
out=$(env W="$work" GH="$work/gh" sh "$repo/tools/gate_candidate.sh" "$base" 2>&1) && fail "main itself was run: $out"
[ ! -f "$work/dispatched" ] || fail "main itself was dispatched"
git push -q origin "$h":refs/heads/other-main 2>/dev/null
git checkout -q -b side "$base" && git commit -q --allow-empty -m moved && git push -q origin side:main
out=$(env W="$work" GH="$work/gh" sh "$repo/tools/gate_candidate.sh" "$h" 2>&1) && fail "a hash behind a moved main was run: $out"
[ ! -f "$work/dispatched" ] || fail "a hash not on top of main was dispatched"

[ "$failures" -eq 0 ] && echo "gate_candidate: ok"
exit "$failures"
