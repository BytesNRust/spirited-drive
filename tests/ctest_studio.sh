#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/ctest_studio.sh with a fake ctest: without STUDIO_WARN=true the command runs as given; with it, the game's tests and the Studio's run apart, a red Studio
# only warns, a red game stays red, and the failed-test log that the retry and the notes read is the game's.
set -eu
src=${1:?source dir}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
tmp=$work/b/Testing/Temporary
mkdir -p "$tmp"
# the fake records each call; FAKE_GAME / FAKE_STUDIO are the test each set fails (empty: green), and it leaves the logs as ctest does
cat > "$work/fake_ctest" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >> "$FAKE_LOG"
case " $* " in *' -L ^studio$ '*) red=${FAKE_STUDIO:-} ;; *) red=${FAKE_GAME:-} ;; esac
rm -f "$FAKE_TMP/LastTestsFailed.log"
printf 'GATE-LOG: %s : it failed\n' "$red" > "$FAKE_TMP/LastTest.log"
[ -z "$red" ] && exit 0
printf '1:%s\n' "$red" > "$FAKE_TMP/LastTestsFailed.log"
exit 8
EOF
chmod +x "$work/fake_ctest"
export FAKE_LOG="$work/calls" FAKE_TMP="$tmp"
run() {
    rm -f "$FAKE_LOG"
    rc=0
    sh "$src/tools/ctest_studio.sh" "$work/fake_ctest" --test-dir "$work/b" -I "1,2" -LE '^signal$' -j 4 > "$work/out" 2>&1 || rc=$?
}

# blocking (a pull request): one call, the arguments untouched, ctest's own exit
STUDIO_WARN=false FAKE_GAME= run
[ "$rc" -eq 0 ] || fail "blocking and green: exit $rc"
[ "$(cat "$FAKE_LOG")" = "--test-dir $work/b -I 1,2 -LE ^signal\$ -j 4" ] || fail "blocking: wrong call: $(cat "$FAKE_LOG")"
STUDIO_WARN= FAKE_GAME=net_a run
[ "$rc" -eq 8 ] || fail "blocking and red: exit $rc, not ctest's"

# warn: the game's set without the Studio's, then the Studio's without the signal ones
STUDIO_WARN=true FAKE_GAME= FAKE_STUDIO= run
[ "$rc" -eq 0 ] || fail "both green: exit $rc"
[ "$(sed -n 1p "$FAKE_LOG")" = "--test-dir $work/b -I 1,2 -LE ^(signal|studio)\$ -j 4" ] || fail "game's call: $(cat "$FAKE_LOG")"
[ "$(sed -n 2p "$FAKE_LOG")" = "--test-dir $work/b -I 1,2 -LE ^signal\$ -j 4 -L ^studio\$" ] || fail "Studio's call: $(cat "$FAKE_LOG")"
grep -q '^::warning::' "$work/out" && fail "a warning with nothing red"

# a red Studio alone: passes, warns with the names, says its notes, leaves no failed test for the retry to read
STUDIO_WARN=true FAKE_GAME= FAKE_STUDIO=editor_x run
[ "$rc" -eq 0 ] || fail "a red Studio alone must pass: exit $rc $(cat "$work/out")"
grep -qx '::warning::Studio red (holds nothing here): editor_x' "$work/out" || fail "no warning: $(cat "$work/out")"
grep -qx 'gate note: editor_x : it failed' "$work/out" || fail "the Studio test's note is lost: $(cat "$work/out")"
[ ! -e "$tmp/LastTestsFailed.log" ] || fail "the Studio's failed test is left for the retry"

# a red game stays red, the Studio's still run, and the logs left are the game's (the retry reads them)
STUDIO_WARN=true FAKE_GAME=net_a FAKE_STUDIO=editor_x run
[ "$rc" -eq 8 ] || fail "a red game must stay red: exit $rc"
[ "$(wc -l < "$FAKE_LOG")" -eq 2 ] || fail "the Studio's tests did not run after a red game"
[ "$(cat "$tmp/LastTestsFailed.log")" = "1:net_a" ] || fail "the retry would read: $(cat "$tmp/LastTestsFailed.log" 2>/dev/null)"
grep -q 'net_a' "$tmp/LastTest.log" || fail "the notes would read the Studio's log"

# a command with no -LE of its own (the Windows job with no CD data) still keeps the two apart, and one with no --test-dir is refused
rm -f "$FAKE_LOG"
STUDIO_WARN=true FAKE_GAME= FAKE_STUDIO= sh "$src/tools/ctest_studio.sh" "$work/fake_ctest" --test-dir "$work/b" --timeout 300 > "$work/out" 2>&1 || fail "no -LE: $(cat "$work/out")"
[ "$(sed -n 1p "$FAKE_LOG")" = "--test-dir $work/b --timeout 300 -LE ^studio\$" ] || fail "no -LE, game's call: $(cat "$FAKE_LOG")"
[ "$(sed -n 2p "$FAKE_LOG")" = "--test-dir $work/b --timeout 300 -L ^studio\$" ] || fail "no -LE, Studio's call: $(cat "$FAKE_LOG")"
rc=0
STUDIO_WARN=true sh "$src/tools/ctest_studio.sh" "$work/fake_ctest" -j 4 > "$work/out" 2>&1 || rc=$?
[ "$rc" -eq 2 ] || fail "a command without --test-dir was run: exit $rc"
echo "ctest_studio: ok"
