#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/studio_red_issue.sh with a fake gh: nothing without the warning; with it, one issue «Studio red» that names the tests, or a comment on the open one.
set -eu
src=${1:?source dir}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
cat > "$work/gh" <<'EOG'
#!/bin/sh
case "$1 $2" in
'api --paginate') printf '11\n12\n' ;;
'api repos/o/r/check-runs/11/annotations') [ -z "${FAKE_RED:-}" ] || printf '%s\n' "Studio red (holds nothing here): $FAKE_RED" 'some other warning' ;;
'api repos/o/r/check-runs/12/annotations') [ -z "${FAKE_RED:-}" ] || printf '%s\n' 'Studio red (holds nothing here): editor_b' ;;
'issue list') printf '%s\n' "${FAKE_OPEN:-}" ;;
'issue create' | 'issue comment') printf '%s\n' "$*" >> "$FAKE_LOG" ;;
*) exit 1 ;;
esac
EOG
chmod +x "$work/gh"
export FAKE_LOG="$work/log"
run() {
    rm -f "$FAKE_LOG"
    GH=$work/gh RUN_ID=5 REPO=o/r RUN_URL=https://example/run/5 DATE=2026-01-02 sh "$src/tools/studio_red_issue.sh" > "$work/out" 2>&1
}
FAKE_RED= run || fail "nothing red: $(cat "$work/out")"
[ ! -e "$FAKE_LOG" ] || fail "an issue with nothing red"
FAKE_RED='editor_a|editor_b' run || fail "red: $(cat "$work/out")"
grep -q '^issue create -R o/r --title Studio red ' "$FAKE_LOG" || fail "no issue: $(cat "$FAKE_LOG")"
grep -q 'editor_a' "$FAKE_LOG" && grep -q 'editor_b' "$FAKE_LOG" || fail "the tests are not named"
[ "$(grep -c 'editor_b' "$FAKE_LOG")" -eq 1 ] || fail "a test named twice"
grep -q -- '--label tech-debt' "$FAKE_LOG" || fail "not labelled tech-debt"
FAKE_RED='editor_a' FAKE_OPEN=77 run || fail "red with the issue open: $(cat "$work/out")"
grep -q '^issue comment 77 ' "$FAKE_LOG" || fail "no comment on the open issue: $(cat "$FAKE_LOG")"
if GH=$work/gh RUN_ID=x REPO=o/r sh "$src/tools/studio_red_issue.sh" > "$work/out" 2>&1; then fail "a bad RUN_ID was taken"; fi
echo "studio_red_issue: ok"
