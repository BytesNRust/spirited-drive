#!/bin/sh
# The internal Studio test folder for Linux (tools/package_studio.sh, Build Test's `studio` input): the game and Studio side by side with what Studio reads beside its program, in one
# .tar.gz that keeps the executable bit. Checked with stand-in programs, and the workflow's part of it.
# usage: package_studio.sh <repo root>
set -u
repo=$1
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
git -C "$repo" rev-parse --is-inside-work-tree >/dev/null 2>&1 || { echo "package_studio: skipped, no git checkout"; exit 77; }
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf=$(name build_test_workflow) || { echo "package_studio: tests/ci/workflows.txt lacks a name" >&2; exit 2; }

mkdir -p "$work/game" "$work/studio" "$work/out"
printf '#!/bin/sh\necho game\n' > "$work/game/tnfs"
printf '#!/bin/sh\necho studio\n' > "$work/studio/tnfs-track-editor"
chmod +x "$work/game/tnfs" "$work/studio/tnfs-track-editor"
echo "SDL licence" > "$work/sdl-licence"

STRIP=true SDL_LICENSE="$work/sdl-licence" sh "$repo/tools/package_studio.sh" "$work/game/tnfs" "$work/studio/tnfs-track-editor" "$work/out" abc123 >"$work/log" 2>&1 || { fail "package_studio.sh: $(cat "$work/log")"; exit 1; }
tarball="$work/out/spirited-drive-studio-linux-abc123.tar.gz"
[ -f "$tarball" ] || { fail "no $tarball: $(ls "$work/out")"; exit 1; }
mkdir "$work/x" && tar -xzf "$tarball" -C "$work/x" || fail "the tarball does not unpack"
d="$work/x/spirited-drive-studio-linux-abc123"
for f in tnfs tnfs-track-editor; do [ -x "$d/$f" ] || fail "$f is missing or not executable"; done
for f in GENERIC.FAM LICENSE NOTICE.md LICENSES/third-party/SDL3/LICENSE.txt tools/car_mask_from_psd.py tools/dash_mask_from_psd.py data/icon/spirited_256.png; do
    [ -f "$d/$f" ] || fail "$f is missing"
done
[ -d "$d/data/car_masks" ] || fail "no data/car_masks"
[ "$(find "$work/x" -mindepth 1 -maxdepth 1 | wc -l)" -eq 1 ] || fail "the tarball holds more than its one folder"

bt="$repo/.github/workflows/$wf"
grep -q 'tools/package_studio.sh' "$bt" || fail "Build Test does not pack Studio for Linux"
grep -q 'spirited-drive-studio-linux-' "$bt" || fail "Build Test uploads no Studio artifact for Linux"

[ "$fails" = 0 ] || exit 1
echo ok
