#!/bin/sh
# tools/check_release_notes.sh: notes with a draft marker ("DRAFT", "[X.Y.Z]", "[WIN]", "[NOCHE") fail and say which; clean notes pass; a missing file passes.
# usage: tests/check_release_notes.sh <repo root>
set -u
repo=$1
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_release=$(name release_workflow) || { echo "check_release_notes: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
chk=$repo/tools/check_release_notes.sh
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
printf '# Spirited Drive 1.0.0\n\nA drafted rewrite, and a draft of the install steps.\n\n## Install\n\n1. Download the file.\n' > "$work/clean.md"
printf '# DRAFT: Spirited Drive\n\ntext\n' > "$work/draft.md"
printf '# Spirited Drive\n\nDownload Spirited-Drive-[X.Y.Z]-macos.dmg\n' > "$work/version.md"
printf '# Spirited Drive\n\n[WIN] the Windows install steps\n' > "$work/win.md"
printf '# Spirited Drive\n\n- Full screen [NOCHE: fix/x] with a key\n' > "$work/noche.md"
"$chk" "$work/clean.md" > /dev/null 2>&1 || fail "notes without a marker did not pass (lower case 'draft' is text, not a marker)"
"$chk" "$work/missing.md" > /dev/null 2>&1 || fail "a missing file did not pass"
for f in draft:DRAFT version:'[X.Y.Z]' win:'[WIN]' noche:'[NOCHE'; do
    name=${f%%:*}
    marker=${f#*:}
    out=$("$chk" "$work/$name.md" 2>&1) && fail "$name.md passed with the marker $marker"
    echo "$out" | grep -qF -- "$marker" || fail "the message does not name $marker: $out"
    echo "$out" | grep -q "line [0-9]" || fail "the message does not give the line: $out"
done
# with the release's tag, the notes must name its version (not the last release's text under a new tag)
named() { printf '%s\n' "$1" > "$work/named.md"; "$chk" "$work/named.md" "$2" > "$work/named.out" 2>&1; }
named '**Spirited Drive** 1.2.0: new things' v1.2.0 || fail "notes that name the version did not pass"
named 'Download Spirited-Drive-1.2.0-macos.dmg' v1.2.0 || fail "a version inside a file name did not count"
named 'This is 1.2.0.' v1.2.0 || fail "a version at a sentence's end did not count"
named '**Spirited Drive** 1.2.0' v1.2.0-rc1 || fail "a pre-release tag did not take notes that name its version"
for other in '**Spirited Drive** 1.1.9' '11.2.0' '1.2.01' '1.2.0.1' '1x2x0'; do
    named "$other" v1.2.0 && fail "notes with '$other' passed for v1.2.0"
    grep -qF -- '1.2.0' "$work/named.out" || fail "the message does not name the version 1.2.0: $(cat "$work/named.out")"
done
"$chk" "$work/missing.md" v1.2.0 > /dev/null 2>&1 && fail "a release with no notes file passed"
"$chk" "$work/clean.md" 1.0.0 > /dev/null 2>&1; [ $? = 2 ] || fail "a tag that is not vX.Y.Z is not a bad argument"
"$chk" a v1.0.0 c > /dev/null 2>&1; [ $? = 2 ] || fail "three arguments did not fail as bad arguments"
# every build job of the release hands the check its tag
[ "$(grep -c 'check_release_notes.sh RELEASE_NOTES.md "$GITHUB_REF_NAME"' "$repo/.github/workflows/${wf_release}")" = "$(grep -c 'check_release_notes.sh' "$repo/.github/workflows/${wf_release}")" ] ||
    fail "${wf_release} runs the notes check without the tag"
# the repository's own notes must still be a file the check can read (they pass or fail by what they hold, never crash)
"$chk" "$repo/RELEASE_NOTES.md" > /dev/null 2>&1; rc=$?
[ "$rc" = 0 ] || [ "$rc" = 1 ] || fail "the real RELEASE_NOTES.md made the check crash (exit $rc)"
[ "$fails" = 0 ] && echo "ok"
[ "$fails" = 0 ]
