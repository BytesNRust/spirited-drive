#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The first-start assistant's CHANGE, headless: the data folder is chosen before anything is copied. location.cfg in the default folder names it, what the Manager had written
# there goes with it, and the next start uses it. A folder with other files gets a "Spirited Drive" folder inside; one that already holds the game's data is used as it is;
# one inside the current folder is refused. The home folder is a temporary one (macOS and Linux find the default folder under it).
# usage: manager_data_choice.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_data_choice.XXXXXX")
work=$(cd "$work" && pwd -P)
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
# run <clicks...>: the paths here have spaces, so each click stays one argument
run() {
    n=$#
    while [ "$n" -gt 0 ]; do
        w=$1
        shift
        set -- "$@" --click "$w"
        n=$((n - 1))
    done
    "$manager" --game "$work/no-game" --frames 3 "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
case $(uname) in
    Darwin) base="$work/home/Library/Application Support/Spirited Drive" ;;
    *) base="$work/home/share/Spirited Drive" ;;
esac
mkdir -p "$base" "$work/cd" "$work/drive" "$work/full"
: > "$work/full/photo.jpg"
printf 'laps=5\n' > "$base/marker.cfg"
# step 2 with the CD chosen
step() { run "drop:$work/cd" assist_next "$@"; }

step assist_change
grep -qxF "choose: data folder" "$work/out" || fail "CHANGE asked for no folder"
[ ! -e "$base/location.cfg" ] || fail "a pointer before a folder was chosen"

# inside the current folder: refused, nothing changes
mkdir "$base/inside"
step assist_change "pickdir:$base/inside"
[ ! -e "$base/location.cfg" ] || fail "a folder inside the data folder was taken"
grep -q '^message: ' "$work/out" || fail "no word on why it was refused"

step assist_change "pickdir:$work/drive"
[ "$(last assistant)" = "2 data=$work/drive/" ] || fail "an empty folder: $(last assistant)"
[ "$(cat "$base/location.cfg")" = "$work/drive/" ] || fail "location.cfg: $(cat "$base/location.cfg" 2>/dev/null)"
[ -e "$work/drive/marker.cfg" ] || fail "what the Manager had written stayed behind"
run
grep -qxF "player folder: $work/drive/" "$work/out" || fail "the next start: $(grep '^player folder' "$work/out")"

rm -f "$base/location.cfg"
step assist_change "pickdir:$work/full"
[ "$(last assistant)" = "2 data=$work/full/Spirited Drive/" ] || fail "a folder with other files: $(last assistant)"

# a folder that already holds the game's data is used as it is: installed, on to Play's side
rm -f "$base/location.cfg"
mkdir -p "$work/old/gamedata"
: > "$work/old/gamedata/NFS_WIN.EXE"
: > "$work/old/gamedata/.accepted"
step assist_change "pickdir:$work/old"
[ "$(cat "$base/location.cfg")" = "$work/old/" ] || fail "a folder with data: $(cat "$base/location.cfg" 2>/dev/null)"
grep -q '^status: Installed|' "$work/out" || fail "the data found is not Installed: $(grep '^status' "$work/out" | tail -1)"

# a folder named by --user is not the player's to move: CHANGE is shaded
"$manager" --user "$work/given" --game "$work/no-game" --frames 3 --click "drop:$work/cd" --click assist_next --click assist_change > "$work/out" 2>&1 || fail "the Manager did not run (--user)"
! grep -q '^choose: data' "$work/out" || fail "CHANGE with --user"
echo ok
