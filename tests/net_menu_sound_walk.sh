#!/usr/bin/env bash
# The Multiplayer screen opened straight from the start (a mode file's `start=network`, the way a race's way back also opens it) has the menu's sound effects
# bank loaded: its highlight and click sounds came only from Game Mode's load, so the screen was silent until the player went back to Game Mode.
# One run: a mode file that starts on the Multiplayer screen (the name box comes first), and the bank must be loaded before the screen shows.
# The title is cut by a LEFT, sent by ELSE only if the name box has not come 1 s on; Escape leaves for Game Mode, and once its mark is there a
# second Escape asks to quit, 1.5 s after it (a shorter gap can come before Game Mode takes keys).
# usage: tests/net_menu_sound_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: net_menu_sound_walk.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
locks=${TNFS_LINK_LOCKS:-${TMPDIR:-/tmp}/tnfs_link_ports}
base=""
keep=${KEEP_LOGS:-}
cleanup() {
    [ -n "$keep" ] && cp "$work"/log* "$keep"/ 2>/dev/null
    [ -n "$base" ] && python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import free_udp_ports as F; F.release(sys.argv[2], int(sys.argv[3]))' "$repo/tools" "$locks" "$base"
    find "${work:?}" -delete 2>/dev/null
}
trap cleanup EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
base=$(python3 -I "$repo/tools/free_udp_ports.py" 16210 1 --lock-dir "$locks") || { echo "FAIL: no free port" >&2; exit 1; }
mkdir -p "$work/user"

run() {   # run SCRIPT LOG
    (cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_VERBOSE=1 TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_KEYS_APART=1 \
        TNFS_INPUT_SCRIPT="$1" timeout -k 5 240 "$exe" --user "$work/user" --net-port "$base" >"$2" 2>&1)
}

printf 'profile=restomod\n' > "$work/user/port.cfg"; printf 'start=network\n' > "$work/user/restomod.cfg"   # the mode's file: the screen the game opens on

script="0:ESC,0:WAIT:mark:movie=:60,500:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=name_box:60,300:TEXT:R,300:ENTER,0:WAIT:mark:screen=network:60"
script="$script,1000:ESC,0:WAIT:mark:screen=game_mode:60,1500:ESC,0:WAIT:mark:yes_no:60,500:Y"
run "$script" "$work/log2" || fail "the run ended with status $?"
grep -qaE "AddressSanitizer|runtime error:|SEGV" "$work/log2" && fail "the game crashed"
grep -q "mark:screen=network" "$work/log2" || fail "the game did not open on the Multiplayer screen"
loaded=$(grep -an "bank front_mw.bnk loaded" "$work/log2" | head -1 | cut -d: -f1)
shown=$(grep -an "mark:screen=network" "$work/log2" | head -1 | cut -d: -f1)
[ -n "$loaded" ] && [ -n "$shown" ] && [ "$loaded" -lt "$shown" ] || fail "the menu's sound bank was not loaded before the Multiplayer screen (bank at '${loaded:-none}', screen at '${shown:-none}')"

[ "$failures" = 0 ] && echo "ok: the Multiplayer screen opened from the start has its menu sounds"
exit $((failures != 0))
