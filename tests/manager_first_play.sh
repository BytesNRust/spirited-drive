#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager's first opening after RecompLauncher's Easy Setup (--first-play, given by the game on a new install whose CD was copied before): its own welcome with the line about
# the anonymous counts, then the usage question, then Play. The first start and the copy are counted once the welcome is shown, the question is asked once (a Manager closed at it
# does not ask again, and keeps no consent), and a start with no --first-play, or one already asked, shows nothing of it.
# usage: manager_first_play.sh <tnfs-launcher> <the CD's folder>
set -eu
manager=$1
cd_files=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_first_play.XXXXXX")
trap 'find "${work:?}" -type l -delete; rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1
fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; echo "GATE-LOG: manager_first_play: $1"; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
# a player folder with the CD's copy made before, as Easy Setup leaves it (nothing else in it)
player() { mkdir -p "$work/$1"; ln -s "$cd_files" "$work/$1/gamedata"; }
run() { dir=$1; shift; clicks=; for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/$dir" --first-play --game "$work/no-game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($dir $*)"; }
flag() { grep -qx "$2=1" "$work/$1/stats.cfg" 2> /dev/null; }

# the welcome first; the counts are sent from it on
player yes
run yes
has "first play: welcome"
# the welcome says the state in a line of its own (drawn apart, in the state colour), and promises only what is next: the usage question, then Drive
has "welcome state: Your CD is copied and the game is ready."
has "welcome next: Next comes one question about usage data. Then pick how you want to play, from the 1996 original to everything new, and press Drive."
flag yes first_start || fail "the first start was not counted at the welcome"
flag yes data_ready || fail "the copy was not counted at the welcome"
flag yes usage_asked || fail "the question was not marked as asked"
! flag yes usage_yes || fail "consent before the question"
[ ! -e "$work/yes/usage.cfg" ] || fail "consent written at the welcome"
# a folder is asked once, so each step has its own: NEXT shows the question, Yes counts and keeps the consent, and Play follows
player next
run next welcome_next
has "copy: ask-usage"
has "page title: UPDATES AND STATISTICS"
has "usage question: Before we hit the road: want to help make it better?"   # the first line of the message, in the state colour: what the player answers
player answered
run answered welcome_next setup_usage_yes
flag answered usage_yes || fail "Yes was not counted"
[ -f "$work/answered/usage.cfg" ] || fail "a Yes kept no consent"
has "page: Drive"

# closed at the question: nothing sent as consent, and it is not asked again
player closed
run closed welcome_next
flag closed usage_asked || fail "closed: not marked as asked"
! flag closed usage_yes || fail "closed: consent"
! flag closed usage_no || fail "closed: an answer that was never given"
[ ! -e "$work/closed/usage.cfg" ] || fail "closed: consent kept"
run closed
again=$(grep -cxF "first play: welcome" "$work/out" || true)
[ "$again" = 0 ] || fail "the welcome came a second time"

# without --first-play there is no welcome
player plain
"$manager" --user "$work/plain" --game "$work/no-game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run (plain)"
! grep -qxF "first play: welcome" "$work/out" || fail "a plain start showed the welcome"
