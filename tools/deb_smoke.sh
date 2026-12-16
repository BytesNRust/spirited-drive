#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs the .deb on clean systems (docker images), as a player does with apt: it brings what it recommends, the program starts and lists no mods (no
# window), it upgrades over an older package of itself, and removing it leaves the player's folder. When an image's package mirror (archive.ubuntu.com,
# deb.debian.org) cannot be reached, that image is NOT CHECKED: a warning says so and the script goes on; any other failure fails.
#
#   tools/deb_smoke.sh DEB IMAGE...
set -eu

[ $# -ge 2 ] || { echo "usage: $0 DEB IMAGE..." >&2; exit 2; }
DEB=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
shift
[ -f "$DEB" ] || { echo "no .deb at $DEB" >&2; exit 1; }

unchecked=
for image in "$@"; do
    echo "== $image"
    rc=0
    docker run --rm -e WITH_MANAGER -v "$DEB:/new.deb:ro" "$image" sh -euc '
        export DEBIAN_FRONTEND=noninteractive HOME=/root SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
        # as a user session has it (a container root has no /usr/games)
        export PATH="$PATH:/usr/games"
        # apt FILE ARGS...: apt-get, its output in FILE; when it fails because the mirror cannot be reached, status 75 (not a fault of the package)
        apt() {
            log=$1
            shift
            apt-get "$@" >"$log" 2>&1 && return 0
            tail -20 "$log"
            if grep -qE "Could not resolve|Temporary failure resolving|Could not connect|Unable to connect|Connection timed out|Connection failed|50[234] +(Bad Gateway|Service|Gateway)" "$log"; then exit 75; fi
            exit 1
        }
        apt /tmp/apt.log update -qq -o APT::Update::Error-Mode=any
        cp /new.deb /tmp/new.deb
        # an older package of the same files, to upgrade from: older than any version a build stamps, an update test build (0.0.1~updatetest) too
        dpkg-deb -R /tmp/new.deb /tmp/older
        sed -i "s/^Version: .*/Version: 0.0.0~older/" /tmp/older/DEBIAN/control
        dpkg-deb --root-owner-group -Zxz --build /tmp/older /tmp/older.deb >/dev/null
        apt /tmp/apt.log install -y -qq /tmp/older.deb
        command -v zenity >/dev/null || { echo "apt did not bring zenity" >&2; exit 1; }
        command -v curl >/dev/null || { echo "apt did not bring curl" >&2; exit 1; }
        spirited-drive --user /tmp/u0 --mods-list
        apt /tmp/apt.log install -y -qq /tmp/new.deb
        want=$(dpkg-deb -f /tmp/new.deb Version)
        got=$(dpkg-query -W -f="\${Version}" spirited-drive)
        [ "$got" = "$want" ] || { echo "after the upgrade the version is $got, not $want" >&2; exit 1; }
        ldd /opt/spirited-drive/tnfs > /tmp/libs.txt
        if grep -q "not found" /tmp/libs.txt; then echo "the program wants a library the package does not depend on" >&2; exit 1; fi
        test -d /opt/spirited-drive/data/car_masks
        test -s /usr/share/applications/spirited-drive.desktop
        test -s /usr/share/icons/hicolor/256x256/apps/spirited-drive.png
        test -s /usr/share/doc/spirited-drive/copyright
        if [ "${WITH_MANAGER:-0}" = 1 ]; then
            # in the package, not on the system: clean images (Ubuntu) install nothing under /usr/share/doc but copyright files
            for lic in MIT-imgui OFL-AtkinsonHyperlegible OFL-CopperplateCC; do
                dpkg-deb -c /tmp/new.deb | grep -q "usr/share/doc/spirited-drive/LICENSES/$lic.txt\$"
            done
            test -s /usr/share/applications/spirited-drive-manager.desktop
            test -s /usr/share/icons/hicolor/256x256/apps/spirited-drive-manager.png
            ldd /opt/spirited-drive/tnfs-launcher > /tmp/libs.txt
            if grep -q "not found" /tmp/libs.txt; then echo "the Manager wants a library the package does not depend on" >&2; exit 1; fi
            spirited-drive-manager --user /tmp/u0 --frames 3 > /tmp/manager.txt
            grep -qx "game: /opt/spirited-drive/tnfs" /tmp/manager.txt
        fi
        # the player folder as a first start makes it (no --user), then the package removed
        spirited-drive --mods-list
        mkdir -p "$HOME/.local/share/Spirited Drive"
        echo kept > "$HOME/.local/share/Spirited Drive/mine.txt"
        apt /tmp/apt.log remove -y -qq spirited-drive
        # the file itself: the shell remembers where it found a command it has run
        if [ -e /usr/games/spirited-drive ] || [ -L /usr/games/spirited-drive ]; then echo "the launcher is still there after remove" >&2; exit 1; fi
        if [ -e /opt/spirited-drive ]; then echo "/opt/spirited-drive is still there after remove" >&2; exit 1; fi
        grep -qx kept "$HOME/.local/share/Spirited Drive/mine.txt"
        echo "deb ok: $want"
    ' || rc=$?
    case $rc in
    0) ;;
    75)
        unchecked="$unchecked $image"
        echo "::warning::deb_smoke: $image NOT CHECKED (its package mirror cannot be reached): the .deb was not installed, upgraded or removed there"
        ;;
    *) exit "$rc" ;;
    esac
done
if [ -n "$unchecked" ]; then echo "deb_smoke: passed, but NOT CHECKED on:$unchecked"; else echo "deb_smoke: ok"; fi
