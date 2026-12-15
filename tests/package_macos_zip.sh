#!/bin/sh
# tools/package_macos_zip.sh: the macOS zip RecompLauncher installs (the app and recomplauncher.json side by side at its top), and the release workflow's steps that make, staple, list and upload it.
# usage: tests/package_macos_zip.sh <repo root>      Where there is no ditto (not a Mac) the zip part is skipped (exit 0, only the workflow checks ran).
set -u
repo=$1
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf=$(name release_workflow) || { echo "package_macos_zip: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
rel=$repo/.github/workflows/$wf
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
grep -q 'tools/package_macos_zip.sh' "$rel" || fail "the release does not make the macOS zip"
grep -q 'stapler staple "dist/Spirited Drive.app"' "$rel" || fail "the app in the zip is not stapled"
grep -q 'spctl --assess --type execute -vv "dist/Spirited Drive.app"' "$rel" || fail "Gatekeeper is not asked about the stapled app"
grep -q 'shasum -a 256 \*.dmg \*.zip > SHA256SUMS-macos.txt' "$rel" || fail "the macOS checksum list does not hold the DMG and the zip"
awk '/^  build-windows:/ {exit !ok} /name: macos-dmg/ {f=1} f && /dist\/\*.zip/ {ok=1}' "$rel" || fail "the macOS job does not upload the zip"
if ! command -v ditto > /dev/null 2>&1; then
    [ "$fails" = 0 ] && { echo "SKIPPED-PART: package_macos_zip: no ditto, the zip part is skipped (the workflow checks are ok)"; exit 0; }
    exit 1
fi
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
mkdir -p "$work/in/Spirited Drive.app/Contents/MacOS" "$work/out"
printf 'x\n' > "$work/in/Spirited Drive.app/Contents/MacOS/tnfs"
printf '{"format":1}\n' > "$work/in/recomplauncher.json"
sh "$repo/tools/package_macos_zip.sh" "$work/in/Spirited Drive.app" "$work/in/recomplauncher.json" "$work/out/z.zip" > /dev/null || fail "package_macos_zip.sh failed"
mkdir -p "$work/x"
ditto -x -k "$work/out/z.zip" "$work/x" 2> /dev/null || fail "the zip does not open"
[ -f "$work/x/recomplauncher.json" ] || fail "recomplauncher.json is not at the zip's top"
[ -f "$work/x/Spirited Drive.app/Contents/MacOS/tnfs" ] || fail "the app is not at the zip's top"
[ "$(ls "$work/x" | wc -l | tr -d ' ')" = 2 ] || fail "the zip holds more than the app and the json"
sh "$repo/tools/package_macos_zip.sh" "$work/in/nope.app" "$work/in/recomplauncher.json" "$work/out/n.zip" > /dev/null 2>&1 && fail "a missing app makes a zip"
[ "$fails" = 0 ]
