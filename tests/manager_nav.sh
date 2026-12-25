#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager's Play and Setup pages to a gamepad, headless: three columns (the menu, the panel's choices, PLAY or the panel's buttons with the links under them); up and down stay in the
# column and go round at its ends, with nothing else lit on the way (frame by frame), left and right change it (buttons side by side first: manager_setup_copy, the usage question), to the column's own choice (the page shown, the profile or its edition, PLAY).
# usage: manager_nav.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
game="$work/game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
# at <widget> <click...>: the focus ends on that widget
at() {
    want=$1
    shift
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
    got=$(grep '^focus: ' "$work/out" | tail -1)
    [ "$got" = "focus: $want" ] || fail "$*: wanted $want, got '$got'"
}
# wraps <widget> <press> <click...>: after the clicks, that last press lights that widget and nothing else, on any frame
wraps() {
    want=$1
    last=$2
    shift 2
    at_end "$@"
    before=$(grep -c '^lit: ' "$work/out")
    at_end "$@" "$last"
    got=$(sed -n 's/^lit: //p' "$work/out" | tail -n +$((before + 1)) | tr '\n' ' ')
    [ "$got" = "$want " ] || fail "$* then $last: lit '$got', wanted only $want"
}
at_end() {
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir -p "$work/player/gamedata"
printf 'profile=restomod\n' > "$work/player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
: > "$work/player/gamedata/NFS_WIN.EXE"
: > "$work/player/gamedata/.accepted"
mkdir -p "$work/player/editions"
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"
printf '#!/bin/sh\nexit 0\n' > "$game"
chmod +x "$game"

# the right column: PLAY and the links under it
at star_link pad:up
at report_link pad:down
at play pad:down pad:down pad:down pad:down
at play pad:down pad:up
wraps star_link pad:up pad:right
wraps play pad:down pad:up
wraps star_link key:Up pad:right
# the other columns go round too
wraps page_exit pad:up pad:left pad:left pad:left
wraps page_play pad:down pad:left pad:left pad:left pad:up
# the middle one: the profiles and, in Restomod, the edition under them
at edition pad:left
at mode_stock pad:left pad:down
at mode_stock pad:left pad:up pad:up pad:up
at play pad:left pad:right
at play pad:down pad:down pad:left pad:right
# the menu: the edition sits under the profiles in their column, so Left from it is the menu
at page_play pad:left pad:left
at page_play pad:left pad:left pad:left
at page_setup pad:left pad:left pad:left pad:down
at edition pad:left pad:left pad:right
at page_setup pad:left pad:left pad:down
at play pad:left pad:down pad:right
# Stock has no edition to pick: the column ends at the profiles
at mode_restomod mode_stock pad:down pad:down
at mode_stock mode_stock pad:down pad:down pad:down
at play mode_stock pad:right
at mode_stock mode_stock pad:right pad:left
# Setup: its buttons and the links are the right column
at setup_open_user page_setup pad:right
at setup_open_game page_setup pad:right pad:down
at setup_choose_game page_setup pad:right pad:down pad:right
at setup_usage page_setup pad:right pad:down pad:right pad:down
at star_link page_setup pad:right pad:up
at page_setup page_setup pad:right pad:down pad:left
# the menu ends in EXIT
at page_exit page_setup pad:down pad:down pad:down pad:down
# the edition is offered only when there is one besides Standard: without it the middle column ends at the profiles
rm -r "$work/player/editions"
at mode_restomod pad:left pad:down pad:down
echo ok
