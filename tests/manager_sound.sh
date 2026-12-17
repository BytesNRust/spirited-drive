#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's highlight sound, headless: the game's menu sound, read from the player's copy of the CD (here a bank the test makes), once each
# time the highlight moves to another item, by the pad or the mouse; nothing when the window opens, and nothing with no bank in the copy.
# usage: manager_sound.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
sounds() { grep -cx 'sound: highlight' "$work/out" || true; }
run() {
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 8 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir -p "$work/player/gamedata/SIMDATA/SOUNDBNK"
: > "$work/player/gamedata/NFS_WIN.EXE"   # a copy of the CD: Setup does not hold the Manager
: > "$work/player/gamedata/.accepted"
printf '#!/bin/sh\nexit 0\n' > "$game"
chmod +x "$game"

run pad:left pad:up
[ "$(sounds)" = 0 ] || fail "a sound with no bank in the copy: $(sounds)"

python3 -I - "$work/player/gamedata/SIMDATA/SOUNDBNK/FRONT_MW.BNK" <<'PY'
import struct, sys
bank = bytearray(512 + 72 + 1600)
struct.pack_into('<I', bank, 4 * 0x47, 512)
struct.pack_into('<I', bank, 512 + 4, 512 + 0x28)
bank[512 + 0x28:512 + 0x2c] = b'EACS'
struct.pack_into('<IBB', bank, 512 + 0x2c, 16000, 2, 1)
struct.pack_into('<II', bank, 512 + 0x3c, 800, 512 + 72)
open(sys.argv[1], 'wb').write(bank)
PY

run
[ "$(sounds)" = 0 ] || fail "a sound as the window opens: $(sounds)"
run pad:left
[ "$(sounds)" = 1 ] || fail "one move of the pad: $(sounds) sounds"
run pad:left pad:up
[ "$(sounds)" = 2 ] || fail "two moves of the pad: $(sounds) sounds"
run mode_stock
[ "$(sounds)" = 1 ] || fail "the pointer on a profile: $(sounds) sounds"
echo "manager_sound: ok"
