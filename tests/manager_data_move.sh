#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Setup's CHANGE, headless: the data of an installed game is moved later. The Manager asks first; the data goes to the folder picked, location.cfg names it and the old
# files are deleted; a folder that already holds the game's data is only used; a folder in use by another program is refused. The home folder is a temporary one.
# usage: manager_data_move.sh <tnfs-launcher> <test_data_folder>
set -eu
manager=$1
probe=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_data_move.XXXXXX")
work=$(cd "$work" && pwd -P)
holder=
trap '[ -z "$holder" ] || kill "$holder" 2>/dev/null || true; rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
said() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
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
change() { run page_setup setup_change_user "$@"; }
# a data folder of an installed game
installed() {
    mkdir -p "$1/gamedata" "$1/mods"
    : > "$1/gamedata/NFS_WIN.EXE"
    : > "$1/gamedata/.accepted"
    printf 'laps=5\n' > "$1/marker.cfg"
}
whole() { [ -e "$1/gamedata/NFS_WIN.EXE" ] && [ -e "$1/marker.cfg" ]; }
case $(uname) in
    Darwin) base="$work/home/Library/Application Support/Spirited Drive" ;;
    *) base="$work/home/share/Spirited Drive" ;;
esac
installed "$base"
mkdir -p "$work/drive" "$work/full"
: > "$work/full/photo.jpg"

change
said "choose: data folder"

# asked first: nothing moves until MOVE, and CANCEL leaves all as it was
change "pickdir:$work/drive"
said "move: ask $work/drive/"
said "page title: MOVE PLAYER DATA"   # every sub-page has a title
[ ! -e "$base/location.cfg" ] && whole "$base" && [ ! -e "$work/drive/gamedata" ] || fail "moved without asking"
change "pickdir:$work/drive" move_no
[ ! -e "$base/location.cfg" ] && whole "$base" && [ ! -e "$work/drive/gamedata" ] || fail "moved after CANCEL"

change "pickdir:$work/drive" move_yes
said "move: done"
[ "$(cat "$base/location.cfg")" = "$work/drive/" ] || fail "location.cfg: $(cat "$base/location.cfg" 2>/dev/null)"
whole "$work/drive" || fail "the data did not arrive"
[ ! -e "$base/gamedata" ] && [ ! -e "$base/marker.cfg" ] || fail "the old files stayed"
grep -q '^message: Your data is now in the new folder' "$work/out" || fail "no word at the end"
[ "$(last 'your data' | sed 's/ ([^(]*)$//')" = "$work/drive" ] || fail "Setup still shows the old folder: $(last 'your data')"
run
said "player folder: $work/drive/"
grep -q '^status: Installed|' "$work/out" || fail "not Installed after the move"

# and back to the default folder: no pointer left
change "pickdir:$base" move_yes
said "move: done"
[ ! -e "$base/location.cfg" ] && whole "$base" && [ ! -e "$work/drive/gamedata" ] || fail "the way back"

# a folder with other files gets a "Spirited Drive" folder inside
change "pickdir:$work/full" move_yes
whole "$work/full/Spirited Drive" && [ -e "$work/full/photo.jpg" ] || fail "a folder with other files"
change "pickdir:$base" move_yes

# a folder that already holds data is used, nothing copied or deleted
installed "$work/old"
printf 'laps=9\n' > "$work/old/marker.cfg"
change "pickdir:$work/old"
said "move: ask use $work/old/"
said "page title: USE THIS FOLDER"
said "move question: Use it from now on?"   # the yes/no question is first on its line, in the state colour
change "pickdir:$work/old" move_yes
[ "$(cat "$base/location.cfg")" = "$work/old/" ] || fail "use: $(cat "$base/location.cfg" 2>/dev/null)"
whole "$base" && [ "$(cat "$work/old/marker.cfg")" = laps=9 ] || fail "use changed files"
rm -f "$base/location.cfg"

# refused with a word: inside the data folder
change "pickdir:$base/mods"
grep -q '^message: ' "$work/out" || fail "no word on why it was refused"
! grep -q '^move: ' "$work/out" || fail "a folder inside the data folder was offered"

# the game or Studio holds the folder: refused, nothing moves
"$probe" hold "$base" "$work/held" &
holder=$!
i=0
while [ ! -e "$work/held" ]; do
    i=$((i + 1))
    [ "$i" -lt 100 ] || fail "the probe never held the folder"
    sleep 0.1
done
mkdir "$work/busy"
change "pickdir:$work/busy" move_yes
grep -q '^message: Close the game' "$work/out" || fail "a folder in use was moved"
whole "$base" && [ ! -e "$base/location.cfg" ] && [ ! -e "$work/busy/gamedata" ] || fail "something moved while in use"
kill "$holder"
holder=

# a folder named by --user is not the player's to move: CHANGE is shaded
installed "$work/given"
"$manager" --user "$work/given" --game "$work/no-game" --frames 3 --click page_setup --click setup_change_user > "$work/out" 2>&1 || fail "the Manager did not run (--user)"
! grep -q '^choose: data' "$work/out" || fail "CHANGE with --user"
echo ok
