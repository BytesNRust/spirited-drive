#!/bin/sh
# The downloads are the game and Spirited Drive Manager, never Studio (2026-11-25; Studio is in progress and stays out). Three things are checked:
#  - the workflows: Release builds with -DTNFS_EDITOR=OFF and packs with GAME_ONLY=1; Build Test has a `studio` input, off by default, that decides the editor's build and the package (and nothing else does);
#  - tools/package_macos.sh honours GAME_ONLY=1 (the game only, whatever the build holds);
#  - tools/check_dmg_contents.sh (the workflows run it on the DMG): a DMG with the game only passes with STUDIO 0 and fails with 1; one with Studio too passes with 1 and fails with 0; a stray file fails.
# usage: tests/package_game_only.sh <repo root>      Where there is no hdiutil the DMG part is skipped (exit 0, only the workflow checks ran).
set -u
repo=$1
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_release=$(name release_workflow) &&
    wf_build_test=$(name build_test_workflow) || { echo "package_game_only: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
rel=$repo/.github/workflows/${wf_release}
bt=$repo/.github/workflows/${wf_build_test}
pk=$repo/tools/package_macos.sh
grep -q -- '-DTNFS_EDITOR=OFF' "$rel" || fail "the release workflow does not configure with -DTNFS_EDITOR=OFF"
grep -q 'GAME_ONLY=1' "$rel" || fail "the release workflow does not package with GAME_ONLY=1"
grep -q 'check_dmg_contents.sh' "$rel" || fail "the release workflow does not check the DMG's contents"
grep -q 'REQUIRE_EDITOR' "$rel" && fail "the release workflow still demands the editor (REQUIRE_EDITOR)"
awk '/^      studio:/ {f=1} f && /default:/ {print $2; exit}' "$bt" | grep -qx false || fail "Build Test has no \`studio\` input with default: false"
grep -q 'TNFS_EDITOR=${{ inputs.studio' "$bt" || fail "Build Test's editor build does not come from the studio input"
grep -q 'GAME_ONLY=1' "$bt" || fail "Build Test does not package with GAME_ONLY=1 when studio is off"
grep -q 'check_dmg_contents.sh' "$bt" || fail "Build Test does not check the DMG's contents"
grep -q 'GAME_ONLY' "$pk" || fail "package_macos.sh does not know GAME_ONLY"
grep -q 'pack_app "$MANAGER_NAME"' "$pk" || fail "package_macos.sh does not pack Spirited Drive Manager"
# (the test package's catalogue step builds it a second time on each: not counted)
[ "$(awk '/- name:/ { skip = /The Catalogue page on/ } !skip' "$bt" | grep -c -- '--target tnfs-launcher')" = 3 ] || fail "Build Test does not build the Manager on the three systems"
grep -q 'check_dmg_manager.sh dist' "$bt" || fail "Build Test does not start the Manager inside the game's app"
grep -q 'NSLocalNetworkUsageDescription' "$pk" || fail "the app does not say why it reaches the local network"
if ! command -v hdiutil > /dev/null 2>&1; then
    [ "$fails" = 0 ] && { echo "SKIPPED-PART: package_game_only: no hdiutil, the DMG part is skipped (the workflow checks are ok)"; exit 0; }
    exit 1
fi
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
chk=$repo/tools/check_dmg_contents.sh
mk() {   # NAME [extra entry]...: a DMG with the game, the Applications link and the extra entries (and the Manager in the one named manager)
    name=$1
    shift
    mkdir -p "$work/$name/Spirited Drive.app/Contents/MacOS"
    : > "$work/$name/Spirited Drive.app/Contents/MacOS/tnfs"
    chmod +x "$work/$name/Spirited Drive.app/Contents/MacOS/tnfs"
    if [ "$name" = manager ]; then
        mkdir -p "$work/$name/Spirited Drive Manager.app/Contents/MacOS"
        : > "$work/$name/Spirited Drive Manager.app/Contents/MacOS/tnfs-launcher"
        chmod +x "$work/$name/Spirited Drive Manager.app/Contents/MacOS/tnfs-launcher"
    fi
    case $name in manager | inside)   # the Manager's program inside the game's app
        : > "$work/$name/Spirited Drive.app/Contents/MacOS/tnfs-launcher"
        chmod +x "$work/$name/Spirited Drive.app/Contents/MacOS/tnfs-launcher" ;;
    esac
    ln -s /Applications "$work/$name/Applications"
    for extra in "$@"; do mkdir -p "$work/$name/$extra"; done
    # makehybrid, not create: the checker only mounts and lists it, and create mounts a scratch volume and compresses (8-12 s each, and its attach
    # 7-11 s, against 1 s and 3.5 s here: it ran into the test's time limit on a loaded machine). The release's own DMG is made by package_macos.sh
    hdiutil makehybrid -quiet -hfs -default-volume-name T -o "$work/$name.dmg" "$work/$name"
}
mk game
mk both "Spirited Drive Studio.app"
mk stray "Notes"
mk manager
mk inside
"$chk" "$work/manager.dmg" 0 1 > /dev/null 2>&1 || fail "a DMG with the Manager did not pass when it is asked for"
"$chk" "$work/manager.dmg" 0 > /dev/null 2>&1 && fail "a DMG with the Manager passed as a download"
"$chk" "$work/game.dmg" 0 1 > /dev/null 2>&1 && fail "a DMG without the Manager passed when it is asked for"
"$chk" "$work/inside.dmg" 0 > /dev/null 2>&1 && fail "a download with the Manager's program inside the game's app passed"
"$chk" "$work/game.dmg" 0 > /dev/null 2>&1 || fail "a game-only DMG did not pass with STUDIO 0"
"$chk" "$work/game.dmg" 1 > /dev/null 2>&1 && fail "a game-only DMG passed with STUDIO 1 (Studio is missing)"
"$chk" "$work/both.dmg" 1 > /dev/null 2>&1 || fail "a DMG with Studio did not pass with STUDIO 1"
"$chk" "$work/both.dmg" 0 > /dev/null 2>&1 && fail "a DMG with Studio passed with STUDIO 0 (it must be the game only)"
"$chk" "$work/stray.dmg" 0 > /dev/null 2>&1 && fail "a DMG with a stray folder passed"
[ "$fails" = 0 ] || exit 1
# check_dmg_manager.sh starts the Manager inside the game's app: it has to run and to name that app's own game
run=$repo/tools/check_dmg_manager.sh
stub() {   # NAME LINE: a DMG whose game app holds a Manager that runs LINE
    mkdir -p "$work/$1/Spirited Drive.app/Contents/MacOS"
    printf '#!/bin/sh\n%s\n' "$2" > "$work/$1/Spirited Drive.app/Contents/MacOS/tnfs-launcher"
    chmod +x "$work/$1/Spirited Drive.app/Contents/MacOS/tnfs-launcher"
    hdiutil makehybrid -quiet -hfs -default-volume-name T -o "$work/$1.dmg" "$work/$1"
}
stub own 'echo "game: $(cd "$(dirname "$0")" && pwd -P)/tnfs"'
stub dotted 'c=$(cd "$(dirname "$0")/.." && pwd -P); echo "game: $c/Resources/../MacOS/tnfs"'
mkdir -p "$work/dotted/Spirited Drive.app/Contents/Resources" && : > "$work/dotted/Spirited Drive.app/Contents/MacOS/tnfs" && hdiutil makehybrid -quiet -ov -hfs -default-volume-name T -o "$work/dotted.dmg" "$work/dotted"
"$run" "$work/dotted.dmg" > /dev/null 2>&1 || fail "a game named through Resources/.. did not pass"
stub other 'echo "game: /Applications/Spirited Drive.app/Contents/MacOS/tnfs"'
stub dies 'echo "game: $(cd "$(dirname "$0")" && pwd -P)/tnfs"; exit 1'
"$run" "$work/own.dmg" > /dev/null 2>&1 || fail "a Manager that names its own app's game did not pass"
"$run" "$work/other.dmg" > /dev/null 2>&1 && fail "a Manager that names another game passed"
"$run" "$work/dies.dmg" > /dev/null 2>&1 && fail "a Manager that dies passed"
"$run" "$work/game.dmg" > /dev/null 2>&1 && fail "a DMG with no Manager inside passed"
echo "ok"
