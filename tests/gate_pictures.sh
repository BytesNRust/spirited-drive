#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/gate_pictures.sh with made-up tools in place of the picture checks: whatever they print, only its verdict lines come out (the CI log is public and the real tools' output
# carries what they read from the CD), and each way of failing is a failure. No game, no CD data.
# The same for tools/ci_skipped_parts.sh: the names of a test log's SKIPPED-PART lines against the expected list, and nothing else of the log.
# usage: gate_pictures.sh REPO
set -u
repo=${1:?usage: gate_pictures.sh REPO}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) || { echo "gate_pictures: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }

tools=$work/tools
mkdir -p "$tools" "$work/build" "$work/data"
secret=CD-SECRET-WORDS
cat > "$tools/golden_frames.sh" <<'SH'
echo "$SECRET: a log of the game" >&2; echo "$SECRET"
# a missing frame: golden_frames' fixed line, then the game's own text with what it read from the CD (the secret) after it; "odd": a line whose name is not one of frames.md5's
if [ "${FAKE_GOLDEN:-good}" = none ]; then
    while read -r _ name; do echo "golden_frames.sh: no $name (status 124, 3 log lines, see below)" >&2; echo "$SECRET: the game's text" >&2; done < "$FAKE_MD5"
    exit 1
fi
# the script gone before any frame: the fixed lines of its early exits (CRLF as on Windows), with the path and the secret after them
if [ "${FAKE_GOLDEN:-good}" = early ]; then printf 'golden_frames.sh: no data in /somewhere/%s\r\n' "$SECRET" >&2; exit 1; fi
if [ "${FAKE_GOLDEN:-good}" = odd ]; then echo "golden_frames.sh: no $SECRET.ppm (status 1, 3 log lines, see below)" >&2; echo "golden_frames.sh: no TR1_v0.ppm (status 1, $SECRET log lines, see below)" >&2; exit 1; fi
if [ "${FAKE_GOLDEN:-good}" = crlf ]; then sed 's/$/\r/' "$FAKE_MD5" > "$2"; exit 0; fi   # a Windows md5 list: CRLF lines
if [ "${FAKE_GOLDEN:-good}" = diff ]; then sed '1s/^[0-9a-f]*/00000000000000000000000000000000/' "$FAKE_MD5" > "$2"; else cp "$FAKE_MD5" "$2"; fi
SH
cat > "$tools/frame_compare.sh" <<'SH'
echo "$SECRET: MISSING (see a log)" >&2
i=0; while [ $i -lt 89 ]; do echo "same  F$i"; i=$((i + 1)); done
case ${FAKE_FRAMES:-good} in
good) echo "same  F89" ;;
diff) echo "DIFF  TR1_v0_4x3_exe"; exit 1 ;;
short) exit 1 ;;
esac
SH
cat > "$tools/menu_compare.sh" <<'SH'
echo "$SECRET on stderr" >&2
case ${FAKE_MENUS:-good} in
good) echo "options: same"; echo "extras: new in B (binA never opened it, see /x/$SECRET); not compared"; echo "menu_compare: 1 same, 0 differ, 0 failed, 1 new in B, of 2" ;;
diff) echo "options: differs 12 px (diff: /x/$SECRET.png)"; echo "content: differs, no pixel count ($SECRET); diff: /x"; echo "menu_compare: 0 same, 2 differ, 0 failed, of 2"; exit 1 ;;
walk) echo "options: walk failed (B), see /x/$SECRET.log"; echo "menu_compare: 0 same, 0 differ, 1 failed, of 1"; exit 3 ;;
leftout) echo "added-setup: left out (no car piece: see $SECRET)" >&2; echo "options: same"; echo "menu_compare: 1 same, 0 differ, 0 failed, of 1" ;;
silent) exit 0 ;;
esac
echo "$SECRET after"
SH
printf '#!/bin/sh\necho %s\nexit "${FAKE_WINDOW:-124}"\n' "$secret" > "$work/build/tnfs"
cp "$work/build/tnfs" "$work/ref_tnfs"
# stands for coreutils' "timeout -k KILL SECONDS COMMAND...": the test needs none on the system (GitHub's macOS has none)
printf '#!/bin/sh\nshift 3\nexec "$@"\n' > "$work/limit"
chmod +x "$work/build/tnfs" "$work/ref_tnfs" "$work/limit"
export GATE_TIMEOUT="$work/limit"

run() {   # run ENV...: the checks with the made-up tools; its output in $out, its status in $rc
    rm -rf "${work:?}/out"
    out=$(env SECRET=$secret FAKE_MD5="$repo/tests/golden/frames.md5" GATE_TOOLS="$tools" GATE_SH=sh GATE_DATA="$work/data" "$@" \
        sh "$repo/tools/gate_pictures.sh" "$work/ref_tnfs" "$work/build" "$work/out" 2>&1)
    rc=$?
    case $out in *"$secret"*) fail "a tool's own output came out ($*): $(printf '%s\n' "$out" | grep -m3 "$secret")" ;; esac
}
has() { printf '%s\n' "$out" | grep -qxF "$1" || fail "no line '$1' in: $out"; }

# no reference binary ("-"): the checks that need none, and it says the menus were not run
out=$(env SECRET=$secret FAKE_MD5="$repo/tests/golden/frames.md5" GATE_TOOLS="$tools" GATE_SH=sh GATE_DATA="$work/data" FAKE_MENUS=walk sh "$repo/tools/gate_pictures.sh" - "$work/build" "$work/out" 2>&1) || fail "no reference: $out"
has "menus: not run (no reference)"
has "golden: 15 same, 0 DIFF, 0 missing"

run FAKE_GOLDEN=good
[ $rc -eq 0 ] || fail "all good is status $rc: $out"
has "golden: 15 same, 0 DIFF, 0 missing"
has "frame_compare: 90 same, 0 DIFF of 90"
has "window_bands: ok"
has "menu options: same"
has "menu extras: new in B"
has "gate_pictures: ok"

refused() {   # refused LINE ENV...: not status 0, LINE said
    line=$1; shift
    run "$@"
    [ $rc -ne 0 ] || fail "$* passed: $out"
    has "$line"
}
refused_early=$(env GATE_TIMEOUT="$work/none" GATE_DATA="$work/data" sh "$repo/tools/gate_pictures.sh" - "$work/build" "$work/out" 2>&1)
[ $? -eq 2 ] && [ "$refused_early" = "gate_pictures: no timeout or gtimeout (coreutils)" ] || fail "with no timeout: $refused_early"
refused "golden: 14 same, 1 DIFF, 0 missing" FAKE_GOLDEN=diff
refused "golden: 0 same, 0 DIFF, 15 missing" FAKE_GOLDEN=none
has "golden: TR1_v0.ppm missing, game status 124, 3 log lines"   # the cause of a missing frame, in fixed words and numbers; the secret after the line is checked by run
has "golden: AL1_v9.ppm missing, game status 124, 3 log lines"
refused "golden: 0 same, 0 DIFF, 15 missing" FAKE_GOLDEN=odd   # a name or a count that is not the fixed form comes out as nothing
case $out in *"golden: "*" missing, game status"*) fail "a line of a made-up form came out: $out" ;; esac
run FAKE_GOLDEN=crlf
has "golden: 15 same, 0 DIFF, 0 missing"   # CRLF lines in the frames' list are the same frames
refused "golden: 0 same, 0 DIFF, 15 missing" FAKE_GOLDEN=early
has "golden: golden_frames.sh status 1, 3 log lines, 0 lines written"   # the script's own status and its log's size, whatever it said
has "golden: golden_frames.sh found no data folder"
refused "frame DIFF TR1_v0_4x3_exe" FAKE_FRAMES=diff
refused "frame_compare: 89 same, 0 DIFF of 90" FAKE_FRAMES=short
refused "window_bands: FAILED (status 3)" FAKE_WINDOW=3
refused "window_bands: FAILED (status 0)" FAKE_WINDOW=0   # it must still be running when the time is up
refused "menu options: differs 12 px" FAKE_MENUS=diff
refused "menu content: differs, no pixel count" FAKE_MENUS=diff
refused "menu options: walk failed (B)" FAKE_MENUS=walk
refused "menu added-setup: left out" FAKE_MENUS=leftout
refused "menu_compare: FAILED (status 0, no summary)" FAKE_MENUS=silent

mkdir -p "$work/b/Testing/Temporary"
log=$work/b/Testing/Temporary/LastTest.log
printf '# a comment\nlinux a\nlinux b\nmacos a\n' > "$work/expected"
parts() {   # parts SYSTEM NAME...: a test log with a SKIPPED-PART line a name, and test output around them; the tool's output in $out, its status in $rc
    system=$1; shift
    { echo "$secret"; for n in "$@"; do echo "SKIPPED-PART: $n: $secret"; echo "$secret"; done; } > "$log"
    out=$(sh "$repo/tools/ci_skipped_parts.sh" "$work/b" "$work/expected" "$system" 2>&1)
    rc=$?
    case $out in *"$secret"*) fail "ci_skipped_parts let the test log out ($system $*): $out" ;; esac
}
parts linux a b; [ $rc -eq 0 ] && [ "$out" = "skipped parts: 2 (a b)" ] || fail "the expected parts: status $rc, $out"
parts linux; [ $rc -eq 0 ] && [ "$out" = "skipped parts: 0" ] || fail "no skipped part: status $rc, $out"
parts linux a c; [ $rc -ne 0 ] || fail "a part not on the list passed: $out"
has "skipped parts: NOT EXPECTED: c"
parts linux a a; [ $rc -ne 0 ] || fail "a part skipped more often than listed passed: $out"
has "skipped parts: NOT EXPECTED: a"
parts macos a b; [ $rc -ne 0 ] || fail "another system's part passed: $out"
has "skipped parts: NOT EXPECTED: b"
parts linux "/$secret/x"; [ $rc -ne 0 ] || fail "a part with no name passed: $out"
has "skipped parts: NOT EXPECTED: (a line with no name)"
rm "$log"
if out=$(sh "$repo/tools/ci_skipped_parts.sh" "$work/b" "$work/expected" linux 2>&1); then fail "ci_skipped_parts with no test log passed: $out"; fi
if out=$(sh "$repo/tools/ci_skipped_parts.sh" "$work/b" "$work/no-list" linux 2>&1); then fail "ci_skipped_parts with no list passed: $out"; fi
# the repository's own list: "system name" lines, and every name is one a test says
grep -v '^#' "$repo/tests/ci/skipped-parts.txt" | while read -r system name rest; do
    case $system in linux | macos | windows) ;; *) echo "bad system '$system'" ;; esac
    [ -z "$rest" ] && grep -q "SKIPPED-PART: $name:" "$repo"/tests/*.sh || echo "no test says SKIPPED-PART: $name"
done > "$work/list.bad"
[ -s "$work/list.bad" ] && fail "tests/ci/skipped-parts.txt: $(cat "$work/list.bad")"

# tools/ci_gate_notes.sh: a failed test's own "GATE-LOG:" lines, cleaned, and nothing else of the test log
mkdir -p "$work/n/Testing/Temporary"
nlog=$work/n/Testing/Temporary/LastTest.log
printf '%s\n' "$secret" "GATE-LOG: t: ran 169 s: step 9: WAIT mark:screen=central timed out after 300 s" "output $secret" "GATE-LOG: t: odd chars \$(id) ;rm -rf \`x\` <b>" "  GATE-LOG: t: indented, not a note" > "$nlog"
out=$(sh "$repo/tools/ci_gate_notes.sh" "$work/n" 2>&1)
case $out in *"gate note: t: ran 169 s: step 9: WAIT mark:screen=central timed out after 300 s"*) ;; *) fail "ci_gate_notes did not print a test's note: $out" ;; esac
case $out in *"$secret"*) fail "ci_gate_notes printed log lines that are not notes: $out" ;; esac
case $out in *indented*) fail "ci_gate_notes printed an indented line: $out" ;; esac
case $out in *'$'* | *';'* | *'`'* | *'<'*) fail "ci_gate_notes let punctuation through: $out" ;; esac
[ "$(printf '%s\n' "$out" | grep -c .)" -eq 2 ] || fail "ci_gate_notes printed another number of lines than the 2 notes: $out"
i=0; : > "$nlog"; while [ $i -lt 60 ]; do echo "GATE-LOG: t: line $i $(printf 'x%.0s' $(seq 1 400))" >> "$nlog"; i=$((i + 1)); done
out=$(sh "$repo/tools/ci_gate_notes.sh" "$work/n" 2>&1)
[ "$(printf '%s\n' "$out" | wc -l | tr -d ' ')" -eq 40 ] || fail "ci_gate_notes printed more than 40 lines"
[ "$(printf '%s\n' "$out" | awk '{ if (length($0) > m) m = length($0) } END { print m }')" -le 312 ] || fail "ci_gate_notes printed a line of more than 300 characters"
printf 'no notes %s\n' "$secret" > "$nlog"
out=$(sh "$repo/tools/ci_gate_notes.sh" "$work/n" 2>&1)
[ -z "$out" ] || fail "ci_gate_notes printed something with no note in the log: $out"
out=$(sh "$repo/tools/ci_gate_notes.sh" "$work/none" 2>&1); [ $? -eq 0 ] || fail "ci_gate_notes with no log is not status 0"
# both Gate jobs run it, and only it: no ctest prints a test's output
has_gate() { grep -qF -e "$1" "$repo/.github/workflows/${wf_gate}" || fail "${wf_gate} has no '$1'"; }
[ "$(grep -c 'run: sh tools/ci_gate_notes.sh build' "$repo/.github/workflows/${wf_gate}")" -eq 2 ] || fail "${wf_gate} does not run ci_gate_notes in both test jobs"
[ "$(grep -A1 'Why a test failed' "$repo/.github/workflows/${wf_gate}" | grep -c 'if: always()')" -eq 2 ] || fail "the gate notes do not run after a failed ctest"

# frame_compare with an OUT_DIR: a passing run deletes its PPMs and keeps the logs (set -f must not stop the cleanup glob: 400 MB of identical pictures stayed). A made-up tnfs
# that writes the picture it is asked for; skipped where there is no timeout (GitHub's macOS: the tool needs it)
if command -v timeout >/dev/null 2>&1 || command -v gtimeout >/dev/null 2>&1; then
    mkdir -p "$work/fcbuild" "$work/fcdata"
    printf '#!/bin/sh\nwhile [ $# -gt 0 ]; do [ "$1" = --screenshot ] && out=$2; shift; done\nprintf P6 > "$out"\n' > "$work/fcbuild/tnfs"
    chmod +x "$work/fcbuild/tnfs"
    mkdir -p "$work/fcbin"
    if ! command -v timeout >/dev/null 2>&1; then ln -s "$(command -v gtimeout)" "$work/fcbin/timeout"; fi
    out=$(env PATH="$work/fcbin:$PATH" TNFS_DATA="$work/fcdata" TRACKS=TR1 VIEWS=0 FORMATS=4:3 LOOKS=exe sh "$repo/tools/frame_compare.sh" "$work/fcbuild" "" "" "$work/fckeep" 2>/dev/null)
    [ "$out" = "same  TR1_v0_4x3_exe" ] || fail "frame_compare with a made-up game: $out"
    left=$(find "$work/fckeep" -name '*.ppm' | wc -l | tr -d ' ')
    [ "$left" -eq 0 ] || fail "a passing frame_compare run kept $left PPMs in its OUT_DIR"
    [ -f "$work/fckeep/A_TR1_v0_4x3_exe.ppm.log" ] || fail "a passing frame_compare run did not keep its logs"
fi
# the picture tools run under MSYS2, where there is no zsh: POSIX sh, and the Gate runs them with sh by default (the zsh ones were golden_frames, frame_compare, menu_compare)
for t in gate_pictures golden_frames frame_compare menu_compare; do
    [ "$(head -1 "$repo/tools/$t.sh")" = '#!/bin/sh' ] || fail "tools/$t.sh is not a #!/bin/sh script"
    sh -n "$repo/tools/$t.sh" || fail "tools/$t.sh does not parse as POSIX sh"
    grep -v '^ *#' "$repo/tools/$t.sh" | grep -qE 'zsh|\[\[ |print -' && fail "tools/$t.sh has a zsh-ism"
done
grep -q '^sh=${GATE_SH:-sh}$' "$repo/tools/gate_pictures.sh" || fail "tools/gate_pictures.sh does not run its checks with sh by default"

[ "$failures" -eq 0 ] && echo "gate_pictures: ok"
exit "$failures"
