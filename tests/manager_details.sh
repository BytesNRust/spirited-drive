#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's detail sheet, headless: beside the Mods page's mods and the Editions page's rows, the selected car, track or tweak with its
# picture, name, origin or author, description and the editions that use it; the game's own cars and tracks too, with the card of the player's CD.
# usage: manager_details.sh <tnfs-launcher> <repository>
set -eu
manager=$1
repo=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager_details.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
player="$work/player"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
# the sheet as the last frame had it
sheet_is() {
    got=$(sed -n 's/^detail: //p' "$work/out" | tail -n 1)
    [ "$got" = "$1" ] || fail "the sheet was '$got', expected '$1'"
}
run() {
    clicks=""
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --data "$work" --user "$player" --game "$work/no game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
# png <file> <width> <height>
png() {
    python3 -I -c 'import sys,zlib,struct
w,h=int(sys.argv[2]),int(sys.argv[3])
def ch(t,d): return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d))
raw=b"".join(b"\0"+bytes((200,30,30))*w for _ in range(h))
open(sys.argv[1],"wb").write(b"\x89PNG\r\n\x1a\n"+ch(b"IHDR",struct.pack(">IIBBBBB",w,h,8,2,0,0,0))+ch(b"IDAT",zlib.compress(raw))+ch(b"IEND",b""))' "$1" "$2" "$3"
}

# two mods: a car with a card and words about itself, a tweak with neither
mkdir -p "$player/mods/kart" "$player/mods/night" "$player/editions"
printf 'id=kart\nname=Kart\nauthor=Ann\ndescription=A small fast kart.\nversion=1.2\ntype=car\nformat=1\n' > "$player/mods/kart/mod.ini"
png "$player/mods/kart/card.png" 309 166
printf 'id=night\nname=Night Lights\nversion=1\nformat=1\n' > "$player/mods/night/mod.ini"
printf 'name=Alpha\ncars=viper,kart\ntracks=alpine\n' > "$player/editions/alpha.ini"

# Installed: the first mod's sheet stands; a name clicked shows that one
run page_installed
sheet_is "kart|Kart|v1.2 - by Ann|A small fast kart.|used=1|card=309x166"
run page_installed show_night
sheet_is "night|Night Lights|v1||used=0|card=none"

# Editions: the game's own cars and tracks, in the standard edition and the player's, and the mods' rows
run page_editions
sheet_is "rx7|Mazda RX-7|Original - Electronic Arts|Original car from the 1996 game|used=1|card=none"
run page_editions pick5
grep -q '^detail: viper|Dodge Viper RT/10|Original - Electronic Arts|Original car from the 1996 game|used=2|card=none$' "$work/out" || fail "no sheet of the car clicked, used by the standard edition and Alpha"
run page_editions tab_tracks
grep -q '^detail: city|City|Original - Electronic Arts|Original track from the 1996 game|used=1|card=none$' "$work/out" || fail "no sheet of the first track"
run page_editions pick9
sheet_is "kart|Kart|v1.2 - by Ann|A small fast kart.|used=1|card=309x166"

# a tab with no piece: no sheet of the car seen before
mv "$player/mods/night" "$work/night"
run page_editions tab_tweaks
sheet_is ""
mv "$work/night" "$player/mods/night"

# with the player's CD, the game's own pieces show their card
art="$repo/original/FRONTEND/ART/CONTROL"
if [ -f "$art/CENTRAL.QFS" ]; then
    cd_copy="$player/gamedata"
    mkdir -p "$cd_copy/FRONTEND/ART/CONTROL" "$cd_copy/SIMDATA/MISC"
    echo stand-in > "$cd_copy/NFS_WIN.EXE"
    echo accepted > "$cd_copy/.accepted"
    cp "$art/CENTRAL.QFS" "$art/RX71.QFS" "$art/CITY.QFS" "$cd_copy/FRONTEND/ART/CONTROL/"
    run page_editions
    grep -q '^detail: rx7|.*|card=[1-9][0-9]*x[1-9][0-9]*$' "$work/out" || fail "the game's car has no card from the CD"
    run page_editions tab_tracks
    grep -q '^detail: city|.*|card=[1-9][0-9]*x[1-9][0-9]*$' "$work/out" || fail "the game's track has no card from the CD"
else
    echo "manager_details: no CD in original/, the CD's cards not checked" >&2
fi
# Add to edition: the page opens the mod's own tab with its sheet
run page_installed use_night add_new
grep -q '^added: night|' "$work/out" || fail "the tweak was not added"
sheet_is "night|Night Lights|v1||used=1|card=none"

echo "ok"
