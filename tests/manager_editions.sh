#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Editions page, headless, on a scratch player folder: New makes an edition; a car and a track are switched off and saved; every
# car off is refused; a tournament is left out; Rename, Duplicate and Delete; the standard edition cannot be changed; the game then reads what the Manager wrote
# (tnfs --mode restomod --edition ID), and races it when the CD data is there.
# usage: manager_editions.sh <tnfs-launcher> <tnfs> <repository>
set -eu
manager=$1
tnfs=$2
repo=$3
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager_editions.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/player" TNFS_NO_SEND=1
mkdir "$work/player"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/player"   # these check Restomod's editions; a fresh install is Restored
editions="$work/player/editions"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ -d "$editions" ] && head -50 "$editions"/*.ini >&2; exit 1; }
open() { "$manager" --data "$work" --user "$work/player" --game "$tnfs" --frames 3 --click page_editions "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"; }
ids() { sed -n "s/^$2 *= *//p" "$editions/$1.ini" | tr ',' '\n' | grep -c .; }

# an installed Edition mod is listed and can be used (the content pages switch it on)
mkdir -p "$work/player/mods/night"
printf 'id=night\nname=Night\nversion=1\ntype=edition\n' > "$work/player/mods/night/mod.ini"
printf 'name=Night\ncars=rx7\ntracks=city\n' > "$work/player/mods/night/edition.ini"
open --click edition1 --click ed_duplicate
[ "$(ls "$editions" | wc -l | tr -d ' ')" = 1 ] || fail "the installed Edition mod is not listed"
rm -rf "${work:?}/player/mods" "${editions:?}"

# the standard edition is shown first and nothing in it changes
open --click row0 --click rows_all
[ ! -d "$editions" ] || [ -z "$(ls "$editions")" ] || fail "the standard edition wrote a file"

open --click ed_new --click page_play --click edition --click edition_edition   # it is in the Play page's list at once
[ -f "$editions/edition.ini" ] || fail "New made no edition"
[ "$(ids edition cars)" = 8 ] && [ "$(ids edition tracks)" = 8 ] || fail "a new edition is not the standard eight and eight"

open --click edition1 --click row0 --click tab_tracks --click row0
[ "$(ids edition cars)" = 7 ] || fail "a car was not switched off"
[ "$(ids edition tracks)" = 7 ] || fail "a track was not switched off"

# the All row: all on (the cars were mixed), then all off, which is refused
open --click edition1 --click rows_all --click rows_all
grep -qxF "why: An edition needs at least one car" "$work/out" || fail "no car left was not refused"
[ "$(ids edition cars)" = 9 ] || fail "the refused change was saved"

first=$(sed -n 's/^cars *= *\([^,]*\).*/\1/p' "$editions/edition.ini")
open --click edition1 --click row_down0
[ "$(sed -n 's/^cars *= *[^,]*, *\([^,]*\).*/\1/p' "$editions/edition.ini")" = "$first" ] || fail "the first car did not move down"

# the Tournaments tab: a stock edition offers all; the first untick writes what is left (the three classes and our three)
open --click edition1 --click tab_tracks --click rows_all   # the eight tracks back: stock content again
open --click edition1 --click tab_tournaments --click row0
grep -qx "tournaments *= *original.b, *original.c, *circuit-masters, *dust-devil-rally, *midnight-cup" "$editions/edition.ini" ||
    fail "the first class was not left out of the edition's tournaments"

open --click edition1 --click ed_rename --type Europa --click name_ok
grep -qx "name *= *Europa" "$editions/edition.ini" || fail "Rename did not"

open --click edition1 --click ed_duplicate
[ "$(ls "$editions" | wc -l | tr -d ' ')" = 2 ] || fail "Duplicate made no copy"
copy=$(ls "$editions" | grep -vx edition.ini)
open --click edition2 --click ed_delete --click delete_ok
[ "$(ls "$editions" | wc -l | tr -d ' ')" = 1 ] || fail "Delete did not remove $copy"

# Make a mod (BYTES-685): the edition shown as a zip in exports/
open --click edition1 --click ed_mod --click mod_ok
[ -f "$work/player/exports/edition-1.0.zip" ] || fail "Make a mod wrote no zip"

# the game reads what the Manager wrote
if "$tnfs" --user "$work/player" --mode restomod --edition nosuch > "$work/out" 2>&1; then fail "the game took an edition that is not there"; fi
grep -q 'Editions: edition$' "$work/out" || fail "the game does not list the edition"
if [ -f "$repo/original/SIMDATA/CARSPECS/DVIPER.PBS" ]; then
    TNFS_FRAMES=1 TNFS_BANDS=0 ASAN_OPTIONS=detect_leaks=0 "$tnfs" --data "$repo/original" --user "$work/player" --mode restomod --edition edition \
        --track AL1 --screenshot "$work/shot.ppm" > "$work/out" 2>&1 || fail "the game did not race the edition"
    ! grep -q "cannot be used" "$work/player/logs/spirited-drive.log" || fail "the game could not use the edition"
fi
echo "ok"
