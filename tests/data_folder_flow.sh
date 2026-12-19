#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The data folder as a player meets it: location.cfg in the default per-user folder names another one. The Manager uses it; one that is not there stops the game with where it
# looked, and nothing is made or written. The home folder is a temporary one (macOS and Linux find the default folder under it).
# usage: data_folder_flow.sh <tnfs> <tnfs-launcher>
set -eu
game=$1
manager=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_data_folder.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true

# a failure also says which check it was and the first three lines of the program's output, in GATE-LOG lines (tools/ci_gate_notes.sh prints them in the Gate's public log; the
# programs here run on a made-up game folder and read nothing of the CD data)
fail() {
    echo "FAIL: $1" >&2; cat "$work/out" >&2
    echo "GATE-LOG: data_folder_flow: $1"
    head -3 "$work/out" | while IFS= read -r line; do echo "GATE-LOG: out: $line"; done
    exit 1
}

case $(uname) in
    Darwin) base="$work/home/Library/Application Support/Spirited Drive" ;;
    *) base="$work/home/share/Spirited Drive" ;;
esac
mkdir -p "$base" "$work/drive/data"
: > "$work/drive/data/.spirited-drive"
printf '%s\n' "$work/drive/data/" > "$base/location.cfg"
"$manager" --game "$work/no-game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -qxF "player folder: $work/drive/data/" "$work/out" || fail "the Manager did not use the folder location.cfg names"

printf '%s\n' "$work/unplugged/data/" > "$base/location.cfg"
ls -a "$base" > "$work/before"
if "$game" --data "$work/no-game" > "$work/out" 2>&1; then fail "the game ran without its data folder"; fi
grep -qxF "The data folder was not found:" "$work/out" || fail "the game did not say that the folder is missing"
grep -qxF "$work/unplugged/data/" "$work/out" || fail "the game did not say where it looked"
[ ! -e "$work/unplugged" ] || fail "the game made the missing folder"
ls -a "$base" | cmp -s - "$work/before" || fail "the game wrote in the default folder"
"$manager" --game "$work/no-game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run with the folder missing"
grep -qx "player folder: " "$work/out" || fail "the Manager named a folder"
[ ! -e "$work/unplugged" ] || fail "the Manager made the missing folder"
ls -a "$base" | cmp -s - "$work/before" || fail "the Manager wrote in the default folder"

# the player deleted the moved folder (its drive is there): as if it was never moved, nothing stops the game or the Manager
rm -rf "${work:?}/drive/data"
printf '%s\n' "$work/drive/data/" > "$base/location.cfg"
"$game" --data "$work/no-game" > "$work/out" 2>&1 || true
! grep -qF "The data folder was not found" "$work/out" || fail "the game stopped for a folder the player deleted"
"$manager" --game "$work/no-game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run with the folder deleted"
# the default folder is the one the system names: the same folder spelled with or without the links on the way (/var is /private/var on a Mac)
phys=$(cd "$base" && pwd -P)
grep -qxF "player folder: $base/" "$work/out" || grep -qxF "player folder: $phys/" "$work/out" || fail "the Manager did not fall back to the default folder"
[ ! -e "$work/drive/data" ] || fail "the folder the player deleted was made again"
