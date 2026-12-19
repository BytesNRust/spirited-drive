#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Play bar, headless: the mode and the edition are chosen with clicks, Play starts the game (a script that keeps its
# arguments) with them, the choice is there the next time, an edition that is gone gives the standard one, a game that fails says so, and
# a game not found can be chosen.
# usage: manager_play.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
unset APPIMAGE
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ ! -f "$work/args" ] || cat "$work/args" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
# run <clicks...>: the Manager with these clicks; the game's arguments, on one line, end up in $got ("" when it was not started)
run() {
    rm -f "$work/args"
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
    got=
    [ ! -f "$work/args" ] || got=$(tr '\n' ' ' < "$work/args")
}
# the edition Restomod was left on is the game's own: restomod.cfg's edition= (empty: the standard one)
edition_is() { [ "$(sed -n 's/^edition=//p' "$work/player/restomod.cfg")" = "$1" ] || fail "restomod.cfg has edition='$(sed -n 's/^edition=//p' "$work/player/restomod.cfg")', expected '$1'"; }
started() { [ "$got" = "--user $work/player ${1:+$1 }" ] || fail "the game got '$got', expected '$1'"; }
stub() { printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s"\nexit %s\n' "$work/args" "$1" > "$game"; chmod +x "$game"; }

mkdir -p "$work/player/editions" "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"   # a copy of the CD: the Setup tab is not in the way
: > "$work/player/gamedata/.accepted"
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"
stub 0

run play
started ""
has "game ended: 0"
has "window closes: the game started"   # a real run ends the window here; a scripted one says so and stays

run mode_restomod edition edition_alpha play
started ""
edition_is alpha
run play
started ""
edition_is alpha

run mode_stock play
started ""
has "about: Factory spec, recalls done."
run mode_restored play
started ""
has "about: Original paint, new bearings."
# the edition is Restomod's: it is still there when Restomod is chosen again
run mode_restomod play
started ""
edition_is alpha

run edition edition_original play
started ""
edition_is ""

# an edition with no car (or no track) of it left: the game would play the standard one, and the Play bar says so before Play
printf 'name=Ghost\ncars=gone-car\ntracks=alpine\n' > "$work/player/editions/ghost.ini"
printf 'name=Void\ncars=viper\ntracks=gone-track\n' > "$work/player/editions/void.ini"
run edition edition_ghost
has "notice: Ghost has no car left: the game plays the standard edition."
run edition edition_void play
has "notice: Void has no track left: the game plays the standard edition."
# the kept choice says so from the start
run
has "notice: Void has no track left: the game plays the standard edition."
# the edition is Restomod's: nothing to say in the other modes
run mode_stock play
run
! grep -q '^notice:' "$work/out" || fail "an edition was spoken of in Stock"
run mode_restomod edition edition_alpha play
run
! grep -q '^notice:' "$work/out" || fail "an edition that can be played had a notice"

run edition edition_alpha play
rm "$work/player/editions/alpha.ini"
run play
started ""
edition_is ""

stub 3
run play
has "game ended: 3"

game="$work/no such game"
run play
grep -q '^game not started: .' "$work/out" || fail "a game that cannot start went unsaid"
[ -z "$got" ] || fail "something was started"
# the window says what the player can do, not the system's words (those go to the log)
grep -q '^message: The game could not be started\. Check Setup' "$work/out" || fail "no plain message: $(grep '^message' "$work/out")"
! grep '^message:' "$work/out" | grep -qi 'posix\|spawn\|descriptor\|No such file' || fail "the message shows the system's text"

# closing the window (SIGTERM is SDL's quit) while the game runs: under --managed-updates the Manager stays until the game ends, else it goes at once
if ! uname -s | grep -qi 'mingw\|msys'; then
    game="$work/slow game"
    printf '#!/bin/sh\n: > "%s"\nsleep 3\n: > "%s"\n' "$work/began" "$work/ended" > "$game"
    chmod +x "$game"
    # close_in_game <args...>: Play, then the window is closed with the game running
    close_in_game() {
        rm -f "$work/began" "$work/ended"
        "$manager" --user "$work/player" --game "$game" --frames 3 --click play "$@" > "$work/out" 2>&1 &
        pid=$!
        n=0
        while [ ! -f "$work/began" ]; do n=$((n + 1)); [ "$n" -lt 300 ] || fail "the game did not start"; sleep 0.1; done
        kill -TERM "$pid"
        wait "$pid" || fail "the closed Manager ended with an error ($*)"
    }
    close_in_game --managed-updates
    [ -f "$work/ended" ] || fail "--managed-updates: the Manager ended with the game still running"
    close_in_game
    [ ! -f "$work/ended" ] || fail "without --managed-updates the Manager waited for the game"
    sleep 3   # the game left running ends before its folder goes
    export APPIMAGE="$work/x.AppImage"   # its mount goes with the program it started
    close_in_game
    [ -f "$work/ended" ] || fail "in an AppImage the Manager ended with the game still running"
    unset APPIMAGE
fi

# with no game found, Choose the game asks for its program ("pick:PATH" answers the dialog); it is kept for the next start
game="$work/chosen game"
stub 0
m() { rm -f "$work/args"; "$manager" --user "$work/player" --frames 3 "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"; }
m --game "" --click page_setup --click setup_choose_game --click "pick:$game" --click page_play --click play
has "game: not found"
has "game chosen: $game"
[ -f "$work/args" ] || fail "Play did not start the chosen game"
m --click page_setup
has "game: $game"
# Setup chooses another; an app folder gives the program inside it, and what is no file changes nothing
mkdir -p "$work/Spirited Drive.app/Contents/MacOS"
: > "$work/Spirited Drive.app/Contents/MacOS/tnfs"
m --click page_setup --click setup_choose_game --click "pick:$work/Spirited Drive.app"
has "game chosen: $work/Spirited Drive.app/Contents/MacOS/tnfs"
m --click page_setup --click setup_choose_game --click "pick:$work/nothing here"
has "game not chosen: $work/nothing here"
# CHANGE asks for the game's folder: a folder holding the program gives the program, one without it changes nothing
mkdir -p "$work/Game Folder" "$work/Empty Folder"
: > "$work/Game Folder/Spirited Drive.exe"
m --click page_setup --click setup_choose_game --click "pick:$work/Game Folder"
has "game chosen: $work/Game Folder/Spirited Drive.exe"
m --click page_setup --click setup_choose_game --click "pick:$work/Empty Folder"
has "game not chosen: $work/Empty Folder"
m --click page_setup --click setup_choose_game --click "pick:$work/Spirited Drive.app"   # what the next test lines expect
m
has "game: $work/Spirited Drive.app/Contents/MacOS/tnfs"
echo "ok"

# the mode is the game's own store: a pick in the Manager is port.cfg's profile= (other lines kept), the game is started without --mode, and a change made there (port.cfg) is what the Manager shows
printf 'psx_dir=\nprofile=restored\nlight_edit=1\n' > "$work/player/port.cfg"
rm -f "$work/player/manager.ini" "$work/player/restomod.cfg"
run mode_stock
[ "$(cat "$work/player/port.cfg")" = "$(printf 'psx_dir=\nprofile=stock\nlight_edit=1')" ] || fail "the pick is not in port.cfg: $(cat "$work/player/port.cfg")"
[ ! -e "$work/player/port.cfg.tmp" ] || fail "a temporary file was left"
! grep -q '^mode=' "$work/player/manager.ini" 2>/dev/null || fail "manager.ini keeps a mode"
printf 'profile=restomod\n' > "$work/player/port.cfg"   # changed in the game
printf 'mode=stock\nedition=nosuch\n' > "$work/player/manager.ini"   # an old Manager's mode and edition are not read
printf 'edition=alpha\n' > "$work/player/restomod.cfg"
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"   # (an earlier check took it away)
run play
started ""
edition_is alpha
