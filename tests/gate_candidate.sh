#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/gate_candidate.sh with a made-up GitHub (gh) and a real git over a bare repository in a scratch folder: it pushes the hash to gate-candidate, runs the Gate there with the
# current main as its base, and says GREEN only for a successful run of that hash in which every job took the CD data. No network, no CD data.
# usage: gate_candidate.sh REPO
set -u
repo=${1:?usage: gate_candidate.sh REPO}
command -v git >/dev/null || { echo "skip: no git"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

git init -q --bare "$work/origin.git"
git init -q -b main "$work/clone"
cd "$work/clone" || exit 1
git remote add origin "$work/origin.git"
git commit -q --allow-empty -m base && git push -q origin main
base=$(git rev-parse HEAD)
git commit -q --allow-empty -m batch
h=$(git rev-parse HEAD)

# the made-up gh: the dispatch is noted in $work/dispatched; the run it makes (id 7) is of the hash gate-candidate holds then
cat > "$work/gh" <<'SH'
#!/bin/sh
case "$1 $2" in
"workflow run") echo "$*" >> "$W/dispatched"; git -C "$W/origin.git" rev-parse gate-candidate > "$W/ran" ;;
"run list")
    if [ -f "$W/ran" ] && [ "${FAKE_NO_RUN:-}" != 1 ]; then echo "7 ${FAKE_SHA:-$(cat "$W/ran")}"; fi
    echo "3 0000000000000000000000000000000000000000" ;;
"run view")
    case "$*" in
    *"--json status"*) echo completed ;;
    *"--json conclusion"*) echo "${FAKE_CONCLUSION:-success}" ;;
    *"--json jobs"*)
        left_out=skipped   # the conclusion of a job that did not run
        printf '%s\n' "success	gate · tests · shard 1" "success	gate · sanitizers · shard 1" "$left_out	gate · macos"
        [ "${FAKE_NO_PICTURES:-}" = 1 ] || echo "success	gate · pictures"
        echo "success	gate" ;;
    *--log*)
        printf 'gate · tests · shard 1\tx\t2026-01-01T00:00:00.0Z cd-data: unpacked\n'
        [ "${FAKE_NO_CD:-}" = 1 ] || printf 'gate · sanitizers · shard 1\tx\t2026-01-01T00:00:00.0Z cd-data: unpacked\n'
        printf 'gate · sanitizers · shard 1\tx\t2026-01-01T00:00:00.0Z \033[36;1mecho cd-data: unpacked\033[0m\n'
        [ "${FAKE_NO_PICTURES:-}" = 1 ] || printf 'gate · pictures\tx\t2026-01-01T00:00:00.0Z cd-data: unpacked\n' ;;
    esac ;;
esac
SH
chmod +x "$work/gh"
run() {   # run ENV... : the script on $h; its output in $out, its status in $rc
    rm -f "$work/dispatched" "$work/ran"
    out=$(env W="$work" GH="$work/gh" GATE_POLL_SECONDS=0 GATE_POLL_TRIES=3 "$@" sh "$repo/tools/gate_candidate.sh" "$h" 2>&1)
    rc=$?
}
red() {   # red WORDS ENV...: not status 0, a RED line with the hash and WORDS
    words=$1; shift
    run "$@"
    [ $rc -ne 0 ] || fail "$* passed: $out"
    printf '%s\n' "$out" | grep -q "^RED $h: .*$words" || fail "no 'RED $h: ...$words' for $*: $out"
    if printf '%s\n' "$out" | grep -q '^GREEN'; then fail "$* says GREEN too: $out"; fi
}

run FAKE_NOTHING=1
[ $rc -eq 0 ] || fail "a good run is status $rc: $out"
printf '%s\n' "$out" | grep -q "^GREEN $h (run 7, base $base)" || fail "no GREEN line with the hash, run and base: $out"
[ "$(git -C "$work/origin.git" rev-parse gate-candidate)" = "$h" ] || fail "gate-candidate does not hold the hash"
[ "$(git -C "$work/origin.git" rev-parse main)" = "$base" ] || fail "main moved"
grep -q -- "--ref gate-candidate" "$work/dispatched" && grep -q -- "base=$base" "$work/dispatched" || fail "dispatched: $(cat "$work/dispatched")"
env W="$work" GH="$work/gh" GATE_POLL_SECONDS=0 sh "$repo/tools/gate_candidate.sh" "$h" -f macos=true >/dev/null 2>&1
grep -q -- "-f macos=true" "$work/dispatched" || fail "an extra input is not passed on: $(cat "$work/dispatched")"

red "failure" FAKE_CONCLUSION=failure
red "CD data" FAKE_NO_CD=1
red "pictures" FAKE_NO_PICTURES=1
red "no run" FAKE_NO_RUN=1
red "no run" FAKE_SHA=1111111111111111111111111111111111111111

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
