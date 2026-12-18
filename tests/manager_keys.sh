#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager with the keyboard only, headless (--click key:NAME presses and releases one key, an SDL key name): a first start's Setup (the CD not yet given) chooses the
# folder or the image of the CD, and Play and Setup are walked in their three columns as with a pad (manager_nav). The usage question and the first PLAY:
# manager_keys_start.sh, which needs the CD.
# usage: manager_keys.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
cd "$work"   # a development build takes an original/ of the current folder for the CD
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ ! -f "$work/args" ] || cat "$work/args" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
run() {
    rm -f "$work/args"
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
# at <widget> <key...>: the focus ends on that widget
at() {
    want=$1
    shift
    run "$@"
    [ "$(last focus)" = "$want" ] || fail "$*: wanted $want, got '$(last focus)'"
}
mkdir "$work/player"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s"\nexit 0\n' "$work/args" > "$game"
chmod +x "$game"

# a first start: the focus is on the menu's SETUP; Right reaches the welcome's NEXT, then CHOOSE, Enter opens its list, and each of its rows asks for what it says
at page_exit key:Down
at assist_next key:Right
at setup_choose key:Right key:Return
run key:Right key:Return key:Return key:Return
has "choose: folder"
run key:Right key:Return key:Return key:Down key:Return
has "choose: image"
[ "$(last page)" = "Setup" ] || fail "the keyboard left Setup with no copy of the CD: $(last page)"
[ ! -f "$work/args" ] || fail "the game was started with no copy of the CD"
# down from SETUP is EXIT (the pages in between are locked), and Enter leaves
at page_setup key:Down key:Up
run key:Down key:Return
has "exit asked"
# Escape closes the list
run key:Right key:Return key:Return key:Escape key:Return key:Return
has "choose: folder"

mkdir -p "$work/player/gamedata"
printf 'mode=restomod\n' > "$work/player/manager.ini"   # these check Restomod's editions; a fresh install is Restored
: > "$work/player/gamedata/NFS_WIN.EXE"
mkdir -p "$work/player/editions"   # an edition besides Standard: the edition is offered
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"
: > "$work/player/gamedata/.accepted"

# an installed player: PLAY is focused at the start and Enter plays
at play
run key:Return
[ -f "$work/args" ] || fail "Enter did not play"
run key:Space
[ -f "$work/args" ] || fail "Space did not play"
# the right column: PLAY and the links under it
at report_link key:Down
at play key:Down key:Up
# the middle one: the profiles and, in Restomod, the edition; then back
at edition key:Left
at mode_stock key:Left key:Up key:Up key:Up
at play key:Left key:Right
# the menu, and Setup from it
at page_play key:Left key:Left key:Left
at page_setup key:Left key:Left key:Left key:Down
run key:Left key:Left key:Left key:Down key:Return
[ "$(last page)" = "Setup" ] || fail "Enter on the menu did not open Setup: $(last page)"
at setup_open_data key:Left key:Left key:Left key:Down key:Return key:Right
at setup_open_user key:Left key:Left key:Left key:Down key:Return key:Right key:Down
at setup_open_game key:Left key:Left key:Left key:Down key:Return key:Right key:Down key:Down
at setup_choose_game key:Left key:Left key:Left key:Down key:Return key:Right key:Down key:Down key:Right
at page_setup key:Left key:Left key:Left key:Down key:Return key:Right key:Down key:Left
run key:Left key:Left key:Left key:Down key:Return key:Right key:Down key:Return
grep -qxF "open folder: $work/player" "$work/out" || fail "OPEN of the player data: $(grep '^open folder' "$work/out")"
echo ok
